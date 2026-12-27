#pragma once

#include <chrono>
#include <optional>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

#include "core/result.hpp"
#include "features/clipboard/clipboard_store.hpp"
#include "platform/clipboard.hpp"

namespace mll {

/// Remembers the texts that are copied, on the disk, and finds and pastes them.
class ClipboardKeeper {
  public:
    struct Choice {
        bool on = true;
        int days = 90;                  ///< Older items are deleted.
        std::vector<std::string> skip;  ///< Text containing one of these is never stored.
        bool operator==(const Choice&) const = default;
    };

    /// `data_folder` ends with "/". Nothing happens before configure().
    explicit ClipboardKeeper(std::string data_folder);
    ~ClipboardKeeper();
    ClipboardKeeper(const ClipboardKeeper&) = delete;
    ClipboardKeeper& operator=(const ClipboardKeeper&) = delete;

    /// Does nothing if the choice did not change. When off, the history stays on the disk.
    void configure(Choice choice);

    /// Once a day, deletes what is too old. Does not wait for that. Call it often.
    void clean_if_due();

    /// Only for queries that start with "clip" or "clipboard".
    [[nodiscard]] std::vector<Result> find(std::string_view query);

    /// Pastes a result in the app in use. Call it right after the menu closed.
    void paste(std::string_view id);

    /// Deletes the whole history, also when off.
    void clear();

  private:
    /// Tests use a private clipboard, never the one of the user.
    friend struct ClipboardKeeperTest;
    ClipboardKeeper(std::string data_folder, const std::string& clipboard_name);

    void keep(std::string_view text);
    /// Deletes what the choice does not allow. With a very big history this takes a second, so it
    /// happens on a thread of its own.
    void clean();
    /// Call this before using the store.
    void wait_for_cleaner();

    std::string file_;
    std::optional<Choice> choice_;
    std::optional<ClipboardStore> store_;  ///< Only while on.
    std::thread cleaner_;
    platform::Clipboard clipboard_;
    std::chrono::sys_seconds next_cleaning_;
};

}  // namespace mll
