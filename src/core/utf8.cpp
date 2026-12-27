#include "core/utf8.hpp"

#include <algorithm>
#include <array>

namespace mll {
namespace {

/// Spaces, and marks that only tell how to show the text around them.
constexpr std::array<CharacterRange, 10> kInvisible = {{{0x00, 0x20},
                                                        {0x7F, 0xA0},
                                                        {0xAD, 0xAD},
                                                        {0x034F, 0x034F},
                                                        {0x061C, 0x061C},
                                                        {0x2000, 0x200F},
                                                        {0x2028, 0x202F},
                                                        {0x205F, 0x206F},
                                                        {0x3000, 0x3000},
                                                        {0xFE00, 0xFE0F}}};
constexpr char32_t kByteOrderMark = 0xFEFF;

bool is_visible(char32_t code) { return code != kByteOrderMark && !is_in(kInvisible, code); }

}  // namespace

bool is_in(std::span<const CharacterRange> ranges, char32_t code) {
    return std::ranges::any_of(ranges, [code](const CharacterRange& range) {
        return code >= range.first && code <= range.last;
    });
}

Character first_character(std::string_view text) {
    const auto lead = static_cast<unsigned char>(text.front());
    if (lead < 0x80) {
        return {lead, 1};
    }
    std::size_t bytes = 0;
    char32_t code = 0;
    if ((lead & 0xE0U) == 0xC0U) {
        bytes = 2;
        code = lead & 0x1FU;
    } else if ((lead & 0xF0U) == 0xE0U) {
        bytes = 3;
        code = lead & 0x0FU;
    } else if ((lead & 0xF8U) == 0xF0U) {
        bytes = 4;
        code = lead & 0x07U;
    } else {
        return {kBrokenCharacter, 1};
    }
    if (text.size() < bytes) {
        return {kBrokenCharacter, 1};
    }
    for (std::size_t i = 1; i < bytes; ++i) {
        if (!is_inside_character(text[i])) {
            return {kBrokenCharacter, 1};
        }
        code = (code << 6U) | (static_cast<unsigned char>(text[i]) & 0x3FU);
    }
    return {code, bytes};
}

void append_character(std::string& text, char32_t code) {
    const auto put = [&text](char32_t byte) { text.push_back(static_cast<char>(byte)); };
    if (code < 0x80) {
        put(code);
    } else if (code < 0x800) {
        put(0xC0U | (code >> 6U));
        put(0x80U | (code & 0x3FU));
    } else if (code < 0x10000) {
        put(0xE0U | (code >> 12U));
        put(0x80U | ((code >> 6U) & 0x3FU));
        put(0x80U | (code & 0x3FU));
    } else {
        put(0xF0U | (code >> 18U));
        put(0x80U | ((code >> 12U) & 0x3FU));
        put(0x80U | ((code >> 6U) & 0x3FU));
        put(0x80U | (code & 0x3FU));
    }
}

bool has_visible(std::string_view text) {
    while (!text.empty()) {
        const Character next = first_character(text);
        if (is_visible(next.code)) {
            return true;
        }
        text.remove_prefix(next.bytes);
    }
    return false;
}

}  // namespace mll
