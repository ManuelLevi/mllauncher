#include "app/file_keeper.hpp"

#include <SDL3/SDL.h>

#include <algorithm>
#include <filesystem>
#include <functional>
#include <set>
#include <system_error>
#include <utility>

#include "core/menu.hpp"
#include "core/text.hpp"

namespace mll {
namespace {

using namespace std::chrono_literals;

/// How long the system collects changes before it tells us.
constexpr auto kTellTime = 1s;
/// Changed folders are read this often, or less if it takes long: 2% of the time
/// at most. While somebody is searching, they are read as soon as we know.
constexpr auto kTimeBetweenLooks = 10s;
constexpr int kRestFactor = 50;
constexpr auto kHurryTime = 1s;

constexpr auto kMaxFileAge = 4h;
constexpr auto kTimeBetweenSaves = 5min;
/// When the system lost track of the changes, everything is read again.
constexpr auto kTimeBetweenFullReads = 1h;

/// Some matches may be gone from the disk, so more are looked up than shown.
constexpr std::size_t kMaxMatches = 4 * Menu::kMaxResults;

bool is_in(std::string_view path, std::string_view folder) {
    return path.starts_with(folder) && (path.size() == folder.size() || path[folder.size()] == '/');
}

}  // namespace

/// Which folders to look into, and which not.
class FileKeeper::Rules {
  public:
    Rules(const Choice& choice, const std::string& home)
        : skip_(choice.skip.begin(), choice.skip.end()),
          avoid_(choice.avoid.begin(), choice.avoid.end()),
          library_(join_path(home, "Library")) {
        update_disks();
        std::vector<std::string> folders;
        for (const std::string& folder : choice.folders) {
            if (auto real = platform::real_folder(folder)) {
                folders.push_back(std::move(*real));
            }
        }
        std::ranges::sort(folders, {}, [](const auto& folder) { return folder.size(); });
        for (std::string& folder : folders) {
            if (std::ranges::none_of(folders_,
                                     [&](const auto& top) { return finds(top, folder); })) {
                folders_.push_back(std::move(folder));
            }
        }

        std::string all = library_;
        std::string histories;
        for (const std::string& folder : folders_) {
            all += "\n+" + folder;
            histories += platform::history_name(folder) + "\n";
        }
        for (const std::string& name : skip_) {
            all += "\n-" + name;
        }
        for (const std::string& folder : avoid_) {
            all += "\n!" + folder;
        }
        id_ = std::hash<std::string>()(all);
        history_ = std::hash<std::string>()(histories);
    }

    /// Without those that are inside another one.
    [[nodiscard]] const std::vector<std::string>& folders() const { return folders_; }
    [[nodiscard]] const std::string& library() const { return library_; }

    /// Tells the index of these folders and rules from others.
    [[nodiscard]] std::uint64_t id() const { return id_; }
    /// The numbers of changes only mean something together with this.
    [[nodiscard]] std::uint64_t history() const { return history_; }

    /// Other disks are not entered. Call this now and then to notice new ones.
    void update_disks() { disks_ = platform::disk_folders(); }

    /// Returns false if it cannot be read, or should not.
    bool read(const std::string& folder, FolderContents& contents) {
        contents.clear();
        if (is_closed(folder) && !std::ranges::contains(folders_, folder)) {
            return false;
        }
        return platform::read_folder(folder, [&](const platform::FolderEntry& entry) {
            if (entry.name.starts_with('.')) {
                return;
            }
            if (entry.is_folder && enters(folder, entry.name)) {
                contents.add_folder(entry.name, entry.id);
            } else {
                contents.add(entry.name);
            }
        });
    }

    /// Whether a change in this folder can be ignored without a closer look.
    [[nodiscard]] bool ignores(std::string_view folder) const {
        return std::ranges::none_of(folders_, [&](const std::string& top) {
            return is_in(folder, top) && all_names(folder.substr(top.size()), [&](auto, auto name) {
                       return !name.starts_with('.') && !skip_.contains(name);
                   });
        });
    }

    [[nodiscard]] bool is_above_all(std::string_view folder) const {
        return std::ranges::any_of(folders_,
                                   [&](const std::string& top) { return is_in(top, folder); });
    }

  private:
    /// Whether looking into `top` comes to `folder` too.
    bool finds(const std::string& top, std::string_view folder) {
        return is_in(folder, top) &&
               all_names(folder.substr(top.size()), [&](std::string_view before, auto name) {
                   return !name.starts_with('.') && enters(top + std::string(before), name);
               });
    }

    bool enters(const std::string& folder, std::string_view name) {
        return !skip_.contains(name) && !is_shown_as_file(name) &&
               !is_closed(join_path(folder, name));
    }

    [[nodiscard]] bool is_closed(std::string_view folder) const {
        return folder == library_ || avoid_.contains(folder) ||
               std::ranges::contains(disks_, folder);
    }

    bool is_shown_as_file(std::string_view name) {
        const std::size_t dot = name.rfind('.');
        if (dot == name.npos || dot + 1 == name.size()) {
            return false;
        }
        const std::string ending(name.substr(dot + 1));
        const auto known = endings_.find(ending);
        if (known != endings_.end()) {
            return known->second;
        }
        return endings_[ending] = platform::is_shown_as_file(ending);
    }

    /// Whether `test(before, name)` is true for every name in a path such as "/a/b".
    template <typename Test>
    static bool all_names(std::string_view path, Test test) {
        for (std::size_t start = 0; start < path.size();) {
            const std::size_t end = std::min(path.find('/', start + 1), path.size());
            if (!test(path.substr(0, start), path.substr(start + 1, end - start - 1))) {
                return false;
            }
            start = end;
        }
        return true;
    }

    std::vector<std::string> folders_;
    std::set<std::string, std::less<>> skip_;
    std::set<std::string, std::less<>> avoid_;
    std::string library_;
    std::vector<std::string> disks_;
    std::map<std::string, bool> endings_;  ///< The answers of the system so far.
    std::uint64_t id_ = 0;
    std::uint64_t history_ = 0;
};

FileKeeper::FileKeeper(std::string data_folder)
    : file_(std::move(data_folder) + "files.index"), home_(platform::home_folder()) {}

FileKeeper::~FileKeeper() {
    {
        const std::lock_guard lock(inbox_lock_);
        inbox_.stop = true;
        interrupted_ = true;
    }
    inbox_changed_.notify_one();
    if (worker_.joinable()) {
        worker_.join();
    }
}

void FileKeeper::configure(Choice choice) {
    if (choice == choice_) {
        return;
    }
    choice_ = std::move(choice);
    {
        const std::lock_guard lock(inbox_lock_);
        inbox_.choice = choice_;
        interrupted_ = true;
    }
    inbox_changed_.notify_one();
    if (!worker_.joinable()) {
        worker_ = std::thread([this] { work(); });
    }
}

std::vector<Result> FileKeeper::find(std::string_view query) const {
    if (query.empty()) {
        return {};
    }
    // The first letter makes the newest files ready for the next ones.
    const auto now = Clock::now();
    if (now - last_hurry_ >= kHurryTime) {
        last_hurry_ = now;
        const std::lock_guard lock(inbox_lock_);
        inbox_.hurry = true;
        inbox_changed_.notify_one();
    }

    std::vector<FileIndex::Found> matches;
    {
        const std::lock_guard lock(store_lock_);
        if (store_) {
            matches = store_->index.find(query, kMaxMatches, platform::run_jobs);
        }
    }
    std::vector<Result> results;
    for (FileIndex::Found& match : matches) {
        if (results.size() == Menu::kMaxResults) {
            break;
        }
        std::string path = join_path(match.folder, match.name);
        if (platform::is_gone(path)) {
            continue;
        }
        const bool in_home = is_in(match.folder, home_);
        results.push_back(
            {.title = std::move(match.name),
             .detail = in_home ? "~" + match.folder.substr(home_.size()) : std::move(match.folder),
             .action = Result::Action::kOpen,
             .value = std::move(path)});
    }
    return results;
}

// ----- on the background thread

void FileKeeper::work() {
    platform::refuse_downloads();
    platform::set_effort(platform::Effort::kLow);
    for (;;) {
        Choice choice;
        {
            std::unique_lock lock(inbox_lock_);
            inbox_changed_.wait(lock, [this] { return inbox_.stop || inbox_.choice; });
            if (inbox_.stop) {
                return;
            }
            choice = *std::exchange(inbox_.choice, std::nullopt);
            inbox_.changes.clear();
            interrupted_ = false;
        }
        keep_up_with(choice);
    }
}

void FileKeeper::keep_up_with(const Choice& choice) {
    set_store(std::nullopt);
    Rules rules(choice, home_);
    if (rules.folders().empty()) {
        std::error_code ignored;
        std::filesystem::remove(file_, ignored);
        return;
    }
    // If the system does not know what happened since then, the old names are still better than
    // nothing until everything is read again.
    bool ready = load(rules) && knows_changes_since_file(rules);
    while (!interrupted_) {
        if (ready || read_everything(rules)) {
            follow_changes(rules);
            ready = false;
            continue;
        }
        // The disk may be full.
        std::unique_lock lock(inbox_lock_);
        inbox_changed_.wait_for(lock, kTimeBetweenFullReads,
                                [this] { return interrupted_.load(); });
    }
}

/// Returns false if there is no good index file for these rules.
bool FileKeeper::load(const Rules& rules) {
    auto file = platform::MappedFile::open(file_);
    if (!file) {
        return false;
    }
    auto index = FileIndex::open(file->bytes());
    if (!index || index->label().rules != rules.id()) {
        return false;
    }
    set_store(Store{std::move(*file), std::move(*index)});
    return true;
}

bool FileKeeper::read_everything(Rules& rules) {
    next_full_read_ = Clock::now() + kTimeBetweenFullReads;
    platform::set_effort(platform::Effort::kLowest);
    rules.update_disks();
    // What changes while reading comes again later.
    const std::uint64_t last_change = platform::last_change();
    platform::NewFile file(file_);
    FileIndexWriter writer(
        rules.folders(), [&](std::string_view bytes) { return file.append(bytes); },
        platform::short_term_memory());
    FolderContents contents(platform::short_term_memory());
    while (!writer.done() && !interrupted_) {
        if (rules.read(writer.next_path(), contents)) {
            writer.add(contents);
        } else {
            writer.add_unreadable();
        }
    }
    platform::set_effort(platform::Effort::kLow);
    if (interrupted_) {
        return false;
    }
    if (!writer.finish({rules.id(), rules.history(), last_change}) || !file.keep() ||
        !load(rules)) {
        SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "Could not save the list of files");
        return false;
    }
    return true;
}

/// Returns when interrupted, or when everything must be read again.
void FileKeeper::follow_changes(Rules& rules) {
    const platform::FolderWatch watch(
        rules.folders(), {rules.library()}, store_->index.label().last_change, kTellTime,
        [&](std::vector<platform::FolderWatch::Change> changes, std::uint64_t last_change) {
            const std::lock_guard lock(inbox_lock_);
            for (platform::FolderWatch::Change& change : changes) {
                if (change.below || !rules.ignores(change.folder)) {
                    inbox_.changes[std::move(change.folder)] |= change.below;
                }
            }
            inbox_.last_change = last_change;
            if (!inbox_.changes.empty()) {
                inbox_changed_.notify_one();
            }
        });

    // They may be readable by now.
    std::map<std::string, bool> changes;
    for (std::string& folder : store_->index.unreadable_folders()) {
        changes.emplace(std::move(folder), false);
    }
    read_again(rules, changes);

    bool lost_track = false;
    auto next_look = Clock::now();
    auto next_save = Clock::now();
    for (;;) {
        std::uint64_t last_change = 0;
        {
            std::unique_lock lock(inbox_lock_);
            const auto is_urgent = [&] { return interrupted_ || inbox_.hurry; };
            const auto has_news = [&] { return is_urgent() || !inbox_.changes.empty(); };
            if (lost_track) {
                inbox_changed_.wait_until(lock, next_full_read_, has_news);
            } else {
                inbox_changed_.wait(lock, has_news);
            }
            inbox_changed_.wait_until(lock, next_look, is_urgent);
            if (interrupted_ || (lost_track && Clock::now() >= next_full_read_)) {
                return;
            }
            if (std::exchange(inbox_.hurry, false)) {
                store_->file.prepare();
                next_look = Clock::now();
            }
            changes = std::exchange(inbox_.changes, {});
            last_change = inbox_.last_change;
        }
        if (changes.empty()) {
            continue;
        }
        const auto start = Clock::now();
        lost_track = lost_track || std::ranges::any_of(changes, [&](const auto& change) {
                         return change.second && rules.is_above_all(change.first);
                     });
        read_again(rules, changes);
        if (!lost_track && last_change != 0 && start >= next_save && should_save()) {
            save(rules, last_change);
            next_save = Clock::now() + kTimeBetweenSaves;
        }
        const auto now = Clock::now();
        next_look = now + std::max<Clock::duration>(kTimeBetweenLooks, (now - start) * kRestFactor);
    }
}

/// Reads these folders, and the new ones in them.
void FileKeeper::read_again(Rules& rules, const std::map<std::string, bool>& changes) {
    rules.update_disks();
    FolderContents contents(platform::short_term_memory());
    std::vector<std::pair<std::string, bool>> waiting(changes.begin(), changes.end());
    while (!waiting.empty() && !interrupted_) {
        const auto [folder, below] = std::move(waiting.back());
        waiting.pop_back();
        if (!store_->index.has_folder(folder) || !rules.read(folder, contents)) {
            continue;
        }
        if (below) {
            for (const FolderContents::Folder& inside : contents.folders) {
                waiting.emplace_back(join_path(folder, contents.name(inside)), true);
            }
        }
        std::vector<std::string> added;
        {
            const std::lock_guard lock(store_lock_);
            added = store_->index.replace(folder, contents);
        }
        if (!below) {
            for (std::string& path : added) {
                waiting.emplace_back(std::move(path), false);
            }
        }
    }
}

bool FileKeeper::knows_changes_since_file(const Rules& rules) const {
    const FileIndexLabel& label = store_->index.label();
    if (label.history != rules.history() || label.last_change > platform::last_change()) {
        return false;
    }
    constexpr auto kMaxReadTime = 1h;  // The file may be this much younger than what is in it.
    std::error_code error;
    const auto written = std::filesystem::last_write_time(file_, error);
    if (error) {
        return false;
    }
    const auto time = std::chrono::time_point_cast<std::chrono::system_clock::duration>(
        std::chrono::file_clock::to_sys(written) - kMaxReadTime);
    return std::ranges::all_of(rules.folders(), [&](const std::string& folder) {
        return platform::knows_changes_since(folder, time);
    });
}

/// A few changes wait for some hours, so that the system still knows the later
/// ones at the next start. Many wait less long: 1 MB waits for an hour.
bool FileKeeper::should_save() const {
    std::error_code error;
    const auto written = std::filesystem::last_write_time(file_, error);
    if (error) {
        return true;
    }
    const std::chrono::duration<double> age =
        std::filesystem::file_time_type::clock::now() - written;
    const std::chrono::duration<double> wait = 1h;
    const auto megabytes = static_cast<double>(store_->index.changes_size()) / (1 << 20);
    return megabytes > 0 && (age > kMaxFileAge || age * megabytes > wait);
}

/// Writes a new index file with the changes in it.
void FileKeeper::save(const Rules& rules, std::uint64_t last_change) {
    platform::NewFile file(file_);
    FileIndexWriter writer(
        rules.folders(),
        [&](std::string_view bytes) { return !interrupted_ && file.append(bytes); },
        platform::short_term_memory());
    store_->index.copy_to(writer);
    const bool is_saved =
        writer.finish({rules.id(), rules.history(), last_change}) && file.keep() && load(rules);
    if (!is_saved && !interrupted_) {
        SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "Could not save the list of files");
    }
}

void FileKeeper::set_store(std::optional<Store> store) {
    const std::lock_guard lock(store_lock_);
    std::swap(store_, store);
}

}  // namespace mll
