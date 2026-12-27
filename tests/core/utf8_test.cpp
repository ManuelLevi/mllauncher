#include "core/utf8.hpp"

#include <initializer_list>
#include <string>
#include <string_view>

#include "check.hpp"

int main() {
    // Every character comes back as it was.
    for (const char32_t code : {U'a', U'ã', U'€', U'🙂', U'\u07FF', U'\uFFFF', U'\U0010FFFF'}) {
        std::string text;
        mll::append_character(text, code);
        const mll::Character read = mll::first_character(text + "b");
        CHECK(read.code == code && read.bytes == text.size());
        CHECK(!mll::is_inside_character(text.front()));
        for (const char c : text.substr(1)) {
            CHECK(mll::is_inside_character(c));
        }
    }

    // Broken text goes on after one byte.
    for (const std::string_view broken : {"\x80", "\xC3", "\xC3x", "\xF0\x9F\x99", "\xFF"}) {
        const mll::Character read = mll::first_character(broken);
        CHECK(read.code == mll::kBrokenCharacter && read.bytes == 1);
    }

    for (const std::string_view nothing :
         {"", " \t\r\n", "\u200B", "\uFEFF \u2060", "\u00A0\u3000", "\u00AD\uFE0F"}) {
        CHECK(!mll::has_visible(nothing));
    }
    for (const std::string_view something : {"a", " .", "\u200B-", "ã", "🙂", "\xFF"}) {
        CHECK(mll::has_visible(something));
    }
    return 0;
}
