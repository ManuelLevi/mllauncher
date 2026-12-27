#include "core/fold.hpp"

#include "core/utf8.hpp"

namespace mll {
namespace {

/// Plain letters for the accented Latin letters U+00C0 to U+017F, in order.
constexpr std::string_view kPlainLatin =
    "aaaaaaaceeeeiiiidnoooooxouuuuyts"
    "aaaaaaaceeeeiiiidnooooo/ouuuuyty"
    "aaaaaaccccccccddddeeeeeeeeeegggg"
    "gggghhhhiiiiiiiiiiiijjkkkllllll"
    "llllnnnnnnnnnoooooooorrrrrrssssss"
    "ssttttttuuuuuuuuuuuuwwyyyzzzzzzs";
constexpr char32_t kLatinFirst = 0xC0;
static_assert(kPlainLatin.size() == 0x180 - kLatinFirst);

bool is_upper(char32_t c) {
    return (c >= 'A' && c <= 'Z') || (c >= 0xC0 && c <= 0xDE && c != 0xD7);
}

bool is_lower(char32_t c) {
    return (c >= 'a' && c <= 'z') || (c >= 0xDF && c <= 0xFF && c != 0xF7);
}

bool is_separator(char32_t c) {
    const bool letter_or_digit =
        (c >= '0' && c <= '9') || (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z');
    return (c < 0x80 && !letter_or_digit) || c == 0xA0;
}

/// Accent marks stored as separate characters, as macOS often does.
bool is_combining_mark(char32_t c) { return c >= 0x300 && c <= 0x36F; }

char32_t to_plain_lower(char32_t c) {
    if (c >= 'A' && c <= 'Z') {
        return c + 32;
    }
    if (c >= kLatinFirst && c < kLatinFirst + kPlainLatin.size()) {
        return static_cast<unsigned char>(kPlainLatin[c - kLatinFirst]);
    }
    if ((c >= 0x391 && c <= 0x3A9) || (c >= 0x410 && c <= 0x42F)) {  // Greek, Cyrillic
        return c + 32;
    }
    if (c >= 0x400 && c <= 0x40F) {  // Cyrillic extras
        return c + 80;
    }
    return c;
}

}  // namespace

Folded fold(std::string_view utf8) {
    Folded folded;
    folded.text.reserve(utf8.size());
    char32_t previous = ' ';
    while (!utf8.empty()) {
        const auto [code, bytes] = first_character(utf8);
        utf8.remove_prefix(bytes);
        if (is_combining_mark(code)) {
            continue;
        }
        if (is_separator(code)) {
            previous = ' ';
            continue;
        }
        const bool new_word = previous == ' ';
        if (new_word && !folded.text.empty()) {
            folded.text.push_back(' ');
        }
        if (new_word || (is_lower(previous) && is_upper(code))) {
            folded.word_starts.push_back(folded.text.size());
        }
        append_character(folded.text, to_plain_lower(code));
        previous = code;
    }
    return folded;
}

}  // namespace mll
