#pragma once

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <memory_resource>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

/// What the file search needs that each system does its own way.
/// Paths are full paths without a slash at the end; the top of the disk is "".
namespace mll::platform {

// ----- threads

/// How this thread shares the processor and the disk with the rest of the system.
enum class Effort {
    kLow,     ///< For short work that somebody may be waiting for.
    kLowest,  ///< For long work. Gives way to everything else.
};
void set_effort(Effort effort);

/// From now on, this thread gets an error instead of a download when it looks
/// into something that is only in the cloud.
void refuse_downloads();

/// Does the jobs 0 to `count` - 1 at the same time and waits for all of them.
void run_jobs(std::size_t count, const std::function<void(std::size_t)>& job);

// ----- folders

struct FolderEntry {
    std::string_view name;
    bool is_folder;    ///< Links are not folders.
    std::uint64_t id;  ///< Another folder with the same path has another one.
};

/// Calls `each` with everything in a folder. Returns false if it cannot be
/// read, or if there is a link in its path.
bool read_folder(const std::string& path, const std::function<void(const FolderEntry&)>& each);

/// Whether the system shows folders with this ending as if they were one file,
/// such as "app" or "photoslibrary".
bool is_shown_as_file(const std::string& ending);

/// Whether nothing is at this path any more. Never downloads anything.
bool is_gone(const std::string& path);

/// The path without links. Nothing if there is no such folder.
std::optional<std::string> real_folder(const std::string& path);

/// Without links, like all paths here.
std::string home_folder();

/// Folders that the system would ask the user about if the app looked into them
/// now, such as the desktop. None once the user has allowed all files.
std::vector<std::string> guarded_folders();

/// Opens the system's settings where the user can allow all files.
void open_file_permission();

/// Where other disks and disk images appear among the folders.
std::vector<std::string> disk_folders();

// ----- memory

/// For large things that are needed for a short time. The system gets this
/// memory back at once; the usual kind stays with the app.
std::pmr::memory_resource& short_term_memory();

// ----- index file

/// A file held in the memory of the system's cache instead of the app's own.
class MappedFile {
  public:
    /// Nothing if it cannot be read or is empty.
    static std::optional<MappedFile> open(const std::string& path);

    [[nodiscard]] std::span<const char> bytes() const { return {data_.get(), size_}; }

    /// Asks the system to read it from the disk if it is not in memory. Returns at once.
    void prepare() const;

  private:
    struct Unmap {
        std::size_t size;
        void operator()(const char* data) const;
    };
    MappedFile(const char* data, std::size_t size) : data_(data, Unmap{size}), size_(size) {}

    std::unique_ptr<const char, Unmap> data_;
    std::size_t size_;
};

/// A new version of a file, only for the user. The old one stays until keep().
class NewFile {
  public:
    explicit NewFile(std::string path);
    /// Leaves nothing behind unless it was kept.
    ~NewFile();
    NewFile(const NewFile&) = delete;
    NewFile& operator=(const NewFile&) = delete;

    /// Returns false if the disk is full or the file cannot be written.
    bool append(std::string_view bytes);
    /// Takes the place of the old version, once it is safely on the disk.
    bool keep();

  private:
    std::string path_;
    std::string new_path_;
    int file_;
};

// ----- changes

/// The number of the last change on any disk. Later changes have higher ones.
std::uint64_t last_change();

/// Names the history of changes of the disk that a folder is on. If it is a
/// different one than before, the numbers of changes from then mean nothing now.
std::string history_name(const std::string& folder);

/// Whether the system still knows all changes since then on the disk that a
/// folder is on. It forgets old ones, sometimes in less than a day.
bool knows_changes_since(const std::string& folder, std::chrono::system_clock::time_point time);

/// Tells which folders have changed, on a thread of its own.
class FolderWatch {
  public:
    struct Change {
        std::string folder;
        bool below;  ///< Anything below the folder may have changed too.
    };
    using OnChanges = std::function<void(std::vector<Change> changes, std::uint64_t last_change)>;

    /// Starts with the changes after the one with the number `since`; until it
    /// has told all of those that are already over, `last_change` is zero.
    /// Collects changes for the time `wait` before it tells them. `except` are
    /// folders to leave out; the system may still tell about them.
    FolderWatch(const std::vector<std::string>& folders, const std::vector<std::string>& except,
                std::uint64_t since, std::chrono::seconds wait, OnChanges on_changes);
    /// No calls come after this.
    ~FolderWatch();
    FolderWatch(const FolderWatch&) = delete;
    FolderWatch& operator=(const FolderWatch&) = delete;

  private:
    struct Stream;
    std::unique_ptr<Stream> stream_;
};

}  // namespace mll::platform
