#include "core/text.hpp"

#include <chrono>
#include <string_view>
#include <vector>

#include "check.hpp"

int main() {
    CHECK(mll::to_lower("Olá ÇA 1Z") == "olá Ça 1z");
    CHECK(mll::to_upper("olá 1z") == "OLá 1Z");

    CHECK(mll::trim("  a b  ") == "a b");
    CHECK(mll::trim("   ").empty() && mll::trim("").empty());

    CHECK((mll::split_words("  one   two ") == std::vector<std::string_view>{"one", "two"}));
    CHECK(mll::split_words("  ").empty());

    std::string_view text = "from here";
    CHECK(!mll::take_prefix(text, "form") && text == "from here");
    CHECK(mll::take_prefix(text, "from ") && text == "here");
    CHECK(!mll::take_prefix(text, "here it is"));

    for (const char c : std::string_view("aZ5\xC3")) {
        CHECK(mll::is_in_word(c));
    }
    for (const char c : std::string_view(" -_./'")) {
        CHECK(!mll::is_in_word(c));
    }

    CHECK(mll::join_path("/a", "b c") == "/a/b c");
    CHECK(mll::join_path("", "a") == "/a");

    using namespace std::chrono_literals;
    CHECK(mll::short_date(2026y / 12 / 5) == "5 Dec");
    CHECK(mll::short_date(2026y / 1 / 31) == "31 Jan");
    return 0;
}
