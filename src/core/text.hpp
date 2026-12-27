#pragma once

#include <chrono>
#include <string>
#include <string_view>
#include <vector>

namespace mll {

/// Small helpers for text. Only plain ASCII letters change case.
std::string to_lower(std::string_view text);
std::string to_upper(std::string_view text);
std::string_view trim(std::string_view text);
std::vector<std::string_view> split_words(std::string_view text);

/// If `text` starts with `prefix`, removes it and returns true.
bool take_prefix(std::string_view& text, std::string_view prefix);

inline bool is_digit(char c) { return c >= '0' && c <= '9'; }
inline bool is_letter(char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z'); }
/// Letters, digits, and all characters that are not ASCII. The rest separates words.
inline bool is_in_word(char c) {
    return is_letter(c) || is_digit(c) || static_cast<unsigned char>(c) >= 0x80U;
}

/// "folder/name"
std::string join_path(std::string_view folder, std::string_view name);

/// "5 Dec"
std::string short_date(std::chrono::year_month_day date);

}  // namespace mll
