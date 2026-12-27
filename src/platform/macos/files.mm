#include "platform/files.hpp"

#import <AppKit/AppKit.h>
#import <CoreServices/CoreServices.h>
#include <SDL3/SDL.h>
#import <UniformTypeIdentifiers/UniformTypeIdentifiers.h>
#include <dirent.h>
#include <fcntl.h>
#include <pthread/qos.h>
#include <sys/mman.h>
#include <sys/mount.h>
#include <sys/resource.h>
#include <sys/stat.h>
#include <unistd.h>

#include <algorithm>
#include <array>
#include <cerrno>
#include <climits>
#include <cstdio>
#include <cstdlib>
#include <new>
#include <utility>

#include "core/text.hpp"
#include "platform/macos/strings.hpp"

namespace mll::platform {
namespace {

/// The system calls the top of the disk "/", we call it "".
const char* system_path(const std::string& path) { return path.empty() ? "/" : path.c_str(); }

std::string from_system_path(std::string_view path) {
    return std::string(path.ends_with('/') ? path.substr(0, path.size() - 1) : path);
}

NSArray<NSString*>* to_paths(const std::vector<std::string>& folders) {
    NSMutableArray<NSString*>* paths = [NSMutableArray array];
    for (const std::string& folder : folders) {
        if (NSString* path = @(system_path(folder))) {
            [paths addObject:path];
        }
    }
    return paths;
}

class PageMemory final : public std::pmr::memory_resource {
    void* do_allocate(std::size_t bytes, std::size_t) override {
        void* const memory =
            mmap(nullptr, bytes, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANON, -1, 0);
        if (memory == MAP_FAILED) {
            throw std::bad_alloc();  // As anywhere else when there is no memory left.
        }
        return memory;
    }
    void do_deallocate(void* memory, std::size_t bytes, std::size_t) override {
        munmap(memory, bytes);
    }
    [[nodiscard]] bool do_is_equal(const memory_resource& other) const noexcept override {
        return this == &other;
    }
};

}  // namespace

// ----- threads

void set_effort(Effort effort) {
    pthread_set_qos_class_self_np(
        effort == Effort::kLowest ? QOS_CLASS_BACKGROUND : QOS_CLASS_UTILITY, 0);
}

void refuse_downloads() {
    setiopolicy_np(IOPOL_TYPE_VFS_MATERIALIZE_DATALESS_FILES, IOPOL_SCOPE_THREAD,
                   IOPOL_MATERIALIZE_DATALESS_FILES_OFF);
}

void run_jobs(std::size_t count, const std::function<void(std::size_t)>& job) {
    dispatch_apply(count, DISPATCH_APPLY_AUTO, ^(std::size_t i) {
      job(i);
    });
}

// ----- folders

bool read_folder(const std::string& path, const std::function<void(const FolderEntry&)>& each) {
    const int file = open(system_path(path), O_RDONLY | O_DIRECTORY | O_CLOEXEC | O_NOFOLLOW_ANY);
    if (file < 0) {
        return false;
    }
    const std::unique_ptr<DIR, decltype(&closedir)> folder(fdopendir(file), closedir);
    if (!folder) {
        close(file);
        return false;
    }
    errno = 0;
    while (const dirent* entry = readdir(folder.get())) {
        const std::string_view name(entry->d_name, entry->d_namlen);
        bool is_folder = entry->d_type == DT_DIR;
        if (entry->d_type == DT_UNKNOWN) {
            struct stat info = {};
            is_folder = fstatat(file, entry->d_name, &info, AT_SYMLINK_NOFOLLOW) == 0 &&
                        S_ISDIR(info.st_mode);
        }
        if (name != "." && name != "..") {
            each({.name = name, .is_folder = is_folder, .id = entry->d_ino});
        }
        errno = 0;
    }
    return errno == 0;
}

bool is_shown_as_file(const std::string& ending) {
    @autoreleasepool {
        NSString* text = to_ns(ending);
        UTType* type =
            text ? [UTType typeWithFilenameExtension:text conformingToType:UTTypeDirectory] : nil;
        return [type conformsToType:UTTypePackage];
    }
}

bool is_gone(const std::string& path) {
    constexpr int kType = IOPOL_TYPE_VFS_MATERIALIZE_DATALESS_FILES;
    const int before = getiopolicy_np(kType, IOPOL_SCOPE_THREAD);
    refuse_downloads();
    struct stat info = {};
    const bool gone = lstat(system_path(path), &info) != 0 && (errno == ENOENT || errno == ENOTDIR);
    setiopolicy_np(kType, IOPOL_SCOPE_THREAD, before);
    return gone;
}

std::optional<std::string> real_folder(const std::string& path) {
    std::array<char, PATH_MAX> real = {};
    struct stat info = {};
    if (realpath(system_path(path), real.data()) == nullptr || stat(real.data(), &info) != 0 ||
        !S_ISDIR(info.st_mode)) {
        return std::nullopt;
    }
    return from_system_path(real.data());
}

std::string home_folder() {
    @autoreleasepool {
        const std::string home = from_system_path(to_utf8(NSHomeDirectory()));
        return real_folder(home).value_or(home);
    }
}

std::vector<std::string> guarded_folders() {
    const std::string home = home_folder();
    // The usual way to know: only apps that may read all files can open this one. Nothing is read
    // from it. macOS never asks about it, but lists the app in its settings from then on.
    const std::string test = home + "/Library/Application Support/com.apple.TCC/TCC.db";
    const int file = open(test.c_str(), O_RDONLY | O_CLOEXEC);
    if (file >= 0) {
        close(file);
        return {};
    }
    std::vector<std::string> folders;
    for (const char* name : {"Desktop", "Documents", "Downloads", "Movies", "Music", "Pictures"}) {
        folders.push_back(join_path(home, name));
    }
    return folders;
}

void open_file_permission() {
    @autoreleasepool {
        NSString* const page = @"x-apple.systempreferences:com.apple.settings.PrivacySecurity."
                               @"extension?Privacy_AllFiles";
        [NSWorkspace.sharedWorkspace openURL:[NSURL URLWithString:page]];
    }
}

std::vector<std::string> disk_folders() {
    struct statfs* disks = nullptr;
    const int count = getmntinfo_r_np(&disks, MNT_NOWAIT);
    const std::unique_ptr<struct statfs, decltype(&std::free)> owner(disks, std::free);
    std::vector<std::string> folders;
    for (const struct statfs& disk :
         std::span(disks, static_cast<std::size_t>(std::max(count, 0)))) {
        folders.push_back(from_system_path(disk.f_mntonname));
    }
    return folders;
}

// ----- memory

std::pmr::memory_resource& short_term_memory() {
    static PageMemory memory;
    return memory;
}

// ----- index file

void MappedFile::Unmap::operator()(const char* data) const {
    munmap(const_cast<char*>(data), size);
}

std::optional<MappedFile> MappedFile::open(const std::string& path) {
    const int file = ::open(path.c_str(), O_RDONLY | O_CLOEXEC);
    if (file < 0) {
        return std::nullopt;
    }
    struct stat info = {};
    const bool usable = fstat(file, &info) == 0 && S_ISREG(info.st_mode) && info.st_size > 0;
    const auto size = usable ? static_cast<std::size_t>(info.st_size) : 0;
    void* const data =
        usable ? mmap(nullptr, size, PROT_READ, MAP_PRIVATE | MAP_RESILIENT_MEDIA, file, 0)
               : MAP_FAILED;
    close(file);
    if (data == MAP_FAILED) {
        return std::nullopt;
    }
    return MappedFile(static_cast<const char*>(data), size);
}

void MappedFile::prepare() const { madvise(const_cast<char*>(data_.get()), size_, MADV_WILLNEED); }

NewFile::NewFile(std::string path)
    : path_(std::move(path)),
      new_path_(path_ + ".new"),
      file_(open(new_path_.c_str(), O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, S_IRUSR | S_IWUSR)) {}

NewFile::~NewFile() {
    if (file_ >= 0) {
        close(file_);
        unlink(new_path_.c_str());
    }
}

bool NewFile::append(std::string_view bytes) {
    while (!bytes.empty()) {
        const ssize_t written = write(file_, bytes.data(), bytes.size());
        if (written <= 0) {
            return false;
        }
        bytes.remove_prefix(static_cast<std::size_t>(written));
    }
    return true;
}

bool NewFile::keep() {
    if (file_ < 0 || fcntl(file_, F_BARRIERFSYNC) != 0 ||
        rename(new_path_.c_str(), path_.c_str()) != 0) {
        return false;
    }
    close(std::exchange(file_, -1));
    return true;
}

// ----- changes

std::uint64_t last_change() { return FSEventsGetCurrentEventId(); }

std::string history_name(const std::string& folder) {
    @autoreleasepool {
        struct stat info = {};
        if (stat(system_path(folder), &info) == 0) {
            if (const CFUUIDRef id = FSEventsCopyUUIDForDevice(info.st_dev)) {
                NSString* name = CFBridgingRelease(CFUUIDCreateString(nullptr, id));
                CFRelease(id);
                return to_utf8(name);
            }
        }
        return to_utf8(NSUUID.UUID.UUIDString);  // Without a history, every time is the first.
    }
}

bool knows_changes_since(const std::string& folder, std::chrono::system_clock::time_point time) {
    struct stat info = {};
    if (stat(system_path(folder), &info) != 0) {
        return false;
    }
    const auto has_changes_before = [&](std::chrono::system_clock::time_point end, bool from_2001) {
        const std::chrono::duration<double> seconds = end.time_since_epoch();
        const double start = from_2001 ? kCFAbsoluteTimeIntervalSince1970 : 0;
        return FSEventsGetLastEventIdForDeviceBeforeTime(info.st_dev, seconds.count() - start) != 0;
    };
    // It should count the time from 2001, but macOS 26 counts it from 1970.
    const bool from_2001 = has_changes_before(std::chrono::system_clock::now(), true);
    return has_changes_before(time, from_2001);
}

struct FolderWatch::Stream {
    OnChanges on_changes;
    bool is_up_to_date = false;
    dispatch_queue_t queue;
    FSEventStreamRef stream;

    static void log_failure() {
        SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "Could not follow the changes of files");
    }

    static void receive(ConstFSEventStreamRef stream, void* self, std::size_t count, void* paths,
                        const FSEventStreamEventFlags* flags, const FSEventStreamEventId*) {
        const std::span all_paths(static_cast<const char* const*>(paths), count);
        const std::span all_flags(flags, count);
        Stream& watch = *static_cast<Stream*>(self);
        std::vector<Change> changes;
        for (std::size_t i = 0; i < count; ++i) {
            if ((all_flags[i] & kFSEventStreamEventFlagHistoryDone) != 0) {
                watch.is_up_to_date = true;
            } else {
                changes.push_back(
                    {.folder = from_system_path(all_paths[i]),
                     .below = (all_flags[i] & kFSEventStreamEventFlagMustScanSubDirs) != 0});
            }
        }
        watch.on_changes(std::move(changes),
                         watch.is_up_to_date ? FSEventStreamGetLatestEventId(stream) : 0);
    }
};

FolderWatch::FolderWatch(const std::vector<std::string>& folders,
                         const std::vector<std::string>& except, std::uint64_t since,
                         std::chrono::seconds wait, OnChanges on_changes)
    : stream_(std::make_unique<Stream>()) {
    constexpr NSUInteger kMaxExcept = 8;  // Set by the system.
    @autoreleasepool {
        stream_->on_changes = std::move(on_changes);
        stream_->queue =
            dispatch_queue_create_with_target("mllauncher.files", DISPATCH_QUEUE_SERIAL,
                                              dispatch_get_global_queue(QOS_CLASS_UTILITY, 0));
        FSEventStreamContext context = {.info = stream_.get()};
        stream_->stream = FSEventStreamCreate(
            nullptr, Stream::receive, &context, (__bridge CFArrayRef)to_paths(folders), since,
            static_cast<CFTimeInterval>(wait.count()), kFSEventStreamCreateFlagNone);
        if (stream_->stream == nullptr) {
            Stream::log_failure();
            return;
        }
        NSArray<NSString*>* left_out = to_paths(except);
        left_out = [left_out subarrayWithRange:NSMakeRange(0, MIN(left_out.count, kMaxExcept))];
        FSEventStreamSetExclusionPaths(stream_->stream, (__bridge CFArrayRef)left_out);
        FSEventStreamSetDispatchQueue(stream_->stream, stream_->queue);
        if (!FSEventStreamStart(stream_->stream)) {
            Stream::log_failure();
        }
    }
}

FolderWatch::~FolderWatch() {
    const FSEventStreamRef stream = stream_->stream;
    if (stream != nullptr) {
        // On its own queue, so that nothing else is going on with it.
        dispatch_sync(stream_->queue, ^{
          FSEventStreamStop(stream);
          FSEventStreamInvalidate(stream);
          FSEventStreamRelease(stream);
        });
    }
}

}  // namespace mll::platform
