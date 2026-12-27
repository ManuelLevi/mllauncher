#pragma once

#include <cstddef>
#include <span>
#include <string>
#include <string_view>

/// Text is kept as UTF-8, where one character takes one to four bytes.
namespace mll {

struct Character {
    char32_t code;
    std::size_t bytes;
};

/// What a broken byte counts as.
inline constexpr char32_t kBrokenCharacter = 0xFFFD;

/// Both ends are part of it.
struct CharacterRange {
    char32_t first;
    char32_t last;
};

bool is_in(std::span<const CharacterRange> ranges, char32_t code);

/// Any byte of a character but the first one.
inline bool is_inside_character(char c) { return (static_cast<unsigned char>(c) & 0xC0U) == 0x80U; }

/// `text` must not be empty.
Character first_character(std::string_view text);

void append_character(std::string& text, char32_t code);

/// Whether there is anything to see: no spaces, line breaks or invisible marks.
bool has_visible(std::string_view text);

}  // namespace mll
