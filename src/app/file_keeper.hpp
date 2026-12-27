#pragma once

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <map>
#include <mutex>
#include <optional>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

#include "core/result.hpp"
#include "features/files/file_index.hpp"
#include "platform/files.hpp"

namespace mll {

/// Finds files and folders by name. Reads the folders once in the background,
/// keeps the names in a file, and then only looks at folders that change.
class FileKeeper {
  public:
    struct Choice {
        std::vector<std::string> folders;  ///< Full paths, usually just the home folder.
        std::vector<std::string> skip;     ///< Names of folders to never look into.
        /// Full paths to not look into either, unless they are in `folders` themselves.
        std::vector<std::string> avoid;
        bool operator==(const Choice&) const = default;
    };

    /// The index file goes in `data_folder`, which ends with "/".
    explicit FileKeeper(std::string data_folder);
    ~FileKeeper();
    FileKeeper(const FileKeeper&) = delete;
    FileKeeper& operator=(const FileKeeper&) = delete;

    /// Returns at once. The first time, results come after a minute or two.
    void configure(Choice choice);

    /// Best matches first. Nothing for less than two letters.
    [[nodiscard]] std::vector<Result> find(std::string_view query) const;

  private:
    using Clock = std::chrono::steady_clock;
    class Rules;

    /// The names, and the file they are in.
    struct Store {
        platform::MappedFile file;
        FileIndex index;
    };

    /// What the background thread should know next.
    struct Inbox {
        std::optional<Choice> choice;
        std::map<std::string, bool> changes;  ///< Folders, and whether to look below them too.
        std::uint64_t last_change = 0;        ///< Zero while older ones are still to come.
        bool hurry = false;                   ///< Somebody is searching.
        bool stop = false;
    };

    // These run on the background thread.
    void work();
    void keep_up_with(const Choice& choice);
    bool load(const Rules& rules);
    [[nodiscard]] bool knows_changes_since_file(const Rules& rules) const;
    bool read_everything(Rules& rules);
    void follow_changes(Rules& rules);
    void read_again(Rules& rules, const std::map<std::string, bool>& changes);
    [[nodiscard]] bool should_save() const;
    void save(const Rules& rules, std::uint64_t last_change);
    void set_store(std::optional<Store> store);

    const std::string file_;
    const std::string home_;
    Choice choice_;

    /// Only the background thread changes the store, so it may read it without the lock.
    mutable std::mutex store_lock_;
    std::optional<Store> store_;
    Clock::time_point next_full_read_;  ///< Of the background thread.

    mutable std::mutex inbox_lock_;
    mutable std::condition_variable inbox_changed_;
    mutable Inbox inbox_;
    std::atomic<bool> interrupted_ = false;  ///< There is a new choice, or it is time to stop.
    mutable Clock::time_point last_hurry_;

    std::thread worker_;
};

}  // namespace mll
