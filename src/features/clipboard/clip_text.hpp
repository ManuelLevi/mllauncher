#pragma once

#include <algorithm>
#include <chrono>
#include <string>
#include <string_view>

#include "core/zone_database.hpp"

/// How the texts of the clipboard history are searched and shown.
namespace mll {

/// Whether `word` is anywhere in `text`. Fast in long texts.
bool has_word(std::string_view text, std::string_view word);

template <typename Words>
bool has_all_words(std::string_view text, const Words& words) {
    return std::ranges::all_of(words, [&](std::string_view word) { return has_word(text, word); });
}

/// Every different word of `text`, folded.
std::string different_words(std::string_view text);

/// `text` without case and accents. Unlike in fold(), punctuation stays: "sk-" is not in "ask".
std::string without_case(std::string_view text);

/// One line of `text`, from near the folded `word` if that is far into a long text.
std::string make_title(std::string_view text, std::string_view word);

/// "just now", "12 min ago", "today 14:05", "yesterday 09:12" or "3 Dec".
std::string describe_time(std::chrono::sys_seconds time, std::chrono::sys_seconds now,
                          const std::string& zone, const ZoneDatabase& zones);

}  // namespace mll
