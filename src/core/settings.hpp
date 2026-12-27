#pragma once

#include <string>
#include <string_view>
#include <vector>

namespace mll {

enum class Look { kSystem, kDark, kLight };

/// What the owner can change. `read_settings(first_settings_text())` gives the defaults,
/// with the lists filled in.
struct Settings {
    Look look = Look::kSystem;
    bool start_at_login = true;
    bool clipboard_history = true;
    int clipboard_days = 90;
    std::vector<std::string> clipboard_skip;  ///< Copied text with one of these is never stored.
    std::vector<std::string> file_folders;    ///< Where file search looks. "~" is the home folder.
    std::vector<std::string> file_skip;       ///< Folder names that file search never looks into.

    bool operator==(const Settings&) const = default;
};

/// Reads one `name = value` per line; lists repeat the name. A line that makes no sense is
/// skipped, so that setting keeps its default and the others still count.
Settings read_settings(std::string_view text);

/// The same text with another look in it. All else stays as the owner wrote it.
std::string with_look(std::string_view text, Look look);

/// The settings file as the owner first sees it.
std::string_view first_settings_text();

}  // namespace mll
