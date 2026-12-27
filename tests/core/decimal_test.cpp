// Runs twice: with the usual code and with the code for macOS before 26.
#include "core/decimal.hpp"

#include <string_view>
#include <utility>

#include "check.hpp"

using mll::take_decimal;

int main() {
    // Takes the number and leaves the rest.
    std::string_view text = "12.5, 3";
    CHECK(take_decimal(text) == 12.5);
    CHECK(text == ", 3");

    for (const auto& [typed, value] : {std::pair<std::string_view, double>{"42", 42},
                                       {"0.1", 0.1},
                                       {".5", 0.5},
                                       {"5.", 5},
                                       {"-3.25", -3.25},
                                       {"4.0e0", 4},
                                       {"4e-3", 0.004},
                                       {"173.295242", 173.295242},
                                       {"0.30000000000000004", 0.1 + 0.2}}) {
        text = typed;
        CHECK(take_decimal(text) == value);
        CHECK(text.empty());
    }

    // Stops where the number does.
    text = "0x1F";
    CHECK(take_decimal(text) == 0);
    CHECK(text == "x1F");
    text = "1e";
    CHECK(take_decimal(text) == 1);
    CHECK(text == "e");

    // Leaves anything else alone.
    for (const std::string_view typed :
         {"", " 5", "+5", ".", "-", "e5", "abc", "1e999", "1e-999"}) {
        text = typed;
        CHECK(!take_decimal(text));
        CHECK(text == typed);
    }

    // Never reads past the end of the text.
    text = std::string_view("12345").substr(0, 2);
    CHECK(take_decimal(text) == 12);
    CHECK(text.empty());
    return 0;
}
