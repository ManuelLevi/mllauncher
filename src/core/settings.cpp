#include "core/settings.hpp"

#include <algorithm>
#include <array>
#include <charconv>
#include <cstddef>
#include <system_error>

#include "core/text.hpp"

namespace mll {
namespace {

constexpr int kMaxDays = 3650;
constexpr std::array<std::string_view, 3> kLooks = {"system", "dark", "light"};  // As in Look.

constexpr std::string_view kFirstText = R"(# Settings of mllauncher
#
# Change what you like and save this file. It counts the next time the menu opens.
# Lines that start with # are only notes. Values need no quotes.
# To add to a list, repeat its line with another value.

# How the menu looks: dark, light, or system to do as the Mac does.
# Typing dark or light in the menu changes this line too.
look = system

# Start mllauncher when you log in: yes or no.
start_at_login = yes

# Remember the text you copy, on this Mac only: yes or no.
# Type clip in the menu to see it, or clip and some words to search it.
# To delete all of it, type forget in the menu.
clipboard_history = yes

# How many days to remember it, from 1 to 3650.
clipboard_days = 90

# Never store copied text that contains one of these.
# What a password manager copies is never stored anyway.
clipboard_skip = password
clipboard_skip = PRIVATE KEY

# Where to search for files. ~ is your home folder.
file_folders = ~

# Never look for files inside folders with these names.
file_skip = node_modules
file_skip = __pycache__
file_skip = site-packages
)";

/// Removes the spaces around `text`, and what looks like one or like nothing in an editor: tabs,
/// the end of a Windows line, and the space that Option+Space types.
std::string_view strip(std::string_view text) {
    constexpr std::array<std::string_view, 4> kSpaces = {" ", "\t", "\r", "\u00A0"};
    const auto starts = [&text](std::string_view space) { return text.starts_with(space); };
    const auto ends = [&text](std::string_view space) { return text.ends_with(space); };
    for (auto it = std::ranges::find_if(kSpaces, starts); it != kSpaces.end();
         it = std::ranges::find_if(kSpaces, starts)) {
        text.remove_prefix(it->size());
    }
    for (auto it = std::ranges::find_if(kSpaces, ends); it != kSpaces.end();
         it = std::ranges::find_if(kSpaces, ends)) {
        text.remove_suffix(it->size());
    }
    return text;
}

void read_switch(std::string_view value, bool& setting) {
    const std::string word = to_lower(value);
    if (word == "yes" || word == "on" || word == "true") {
        setting = true;
    } else if (word == "no" || word == "off" || word == "false") {
        setting = false;
    }
}

void read_days(std::string_view value, int& setting) {
    int days = 0;
    const char* end = value.data() + value.size();
    const auto [rest, error] = std::from_chars(value.data(), end, days);
    if (error == std::errc() && rest == end && days >= 1 && days <= kMaxDays) {
        setting = days;
    }
}

void read_look(std::string_view value, Look& setting) {
    const auto found = std::ranges::find(kLooks, to_lower(value));
    if (found != kLooks.end()) {
        setting = static_cast<Look>(found - kLooks.begin());
    }
}

struct Line {
    std::string name;
    std::string_view value;  ///< Can be empty.
};

/// Notes need no special care: no setting has a name that starts with "#".
Line split(std::string_view line) {
    const auto equals = line.find('=');
    if (equals == std::string_view::npos) {
        return {};
    }
    return {to_lower(strip(line.substr(0, equals))), strip(line.substr(equals + 1))};
}

void read_line(std::string_view line, Settings& settings) {
    const auto [name, value] = split(line);
    if (value.empty()) {
        return;  // Every text contains an empty one, so an empty filter would stop everything.
    }
    if (name == "look") {
        read_look(value, settings.look);
    } else if (name == "start_at_login") {
        read_switch(value, settings.start_at_login);
    } else if (name == "clipboard_history") {
        read_switch(value, settings.clipboard_history);
    } else if (name == "clipboard_days") {
        read_days(value, settings.clipboard_days);
    } else if (name == "clipboard_skip") {
        settings.clipboard_skip.emplace_back(value);
    } else if (name == "file_folders") {
        settings.file_folders.emplace_back(value);
    } else if (name == "file_skip") {
        settings.file_skip.emplace_back(value);
    }
}

}  // namespace

Settings read_settings(std::string_view text) {
    Settings settings;
    take_prefix(text, "\uFEFF");  // Some editors put this invisible mark first.
    while (!text.empty()) {
        const std::string_view line = text.substr(0, text.find('\n'));
        read_line(line, settings);
        text.remove_prefix(std::min(line.size() + 1, text.size()));
    }
    if (settings.file_folders.empty()) {
        settings.file_folders.emplace_back("~");
    }
    return settings;
}

std::string with_look(std::string_view text, Look look) {
    const std::string_view word = kLooks.at(static_cast<std::size_t>(look));
    std::string changed(text);
    // The last one counts, so change that one.
    for (std::size_t end = text.size();;) {
        const std::size_t newline = end == 0 ? text.npos : text.rfind('\n', end - 1);
        const std::size_t start = newline == text.npos ? 0 : newline + 1;
        const auto [name, value] = split(text.substr(start, end - start));
        if (name == "look" && !value.empty()) {
            changed.replace(static_cast<std::size_t>(value.data() - text.data()), value.size(),
                            word);
            return changed;
        }
        if (start == 0) {
            break;
        }
        end = start - 1;
    }
    if (!changed.empty() && !changed.ends_with('\n')) {
        changed += '\n';
    }
    return changed + "look = " + std::string(word) + "\n";
}

std::string_view first_settings_text() { return kFirstText; }

}  // namespace mll
