#include "core/number.hpp"

#include <optional>
#include <string_view>

#include "check.hpp"

namespace {

/// Reads the whole text as one number.
std::optional<double> read(std::string_view text) {
    const auto number = mll::take_number(text);
    return text.empty() ? number : std::nullopt;
}

}  // namespace

int main() {
    using mll::format_money;
    using mll::format_number;

    // Both ways of writing decimals and thousands.
    CHECK(read("42") == 42);
    CHECK(read("1234.5") == 1234.5);
    CHECK(read("1,234.5") == 1234.5);
    CHECK(read("1.234,5") == 1234.5);
    CHECK(read("1,234,567") == 1234567);
    CHECK(read("1.234.567") == 1234567);
    CHECK(read("0,5") == 0.5);
    CHECK(read("12,50") == 12.5);
    CHECK(read("0,125") == 0.125);
    CHECK(read("1,500") == 1500);
    CHECK(read("1.500") == 1.5);
    CHECK(read(".5") == 0.5);
    CHECK(read("5.") == 5);

    // Not numbers.
    CHECK(!read(""));
    CHECK(!read("."));
    CHECK(!read("abc"));
    CHECK(!read("1,23,456"));
    CHECK(!read("1.2.3"));
    CHECK(!read("1,2345,678"));

    // Only the number is taken.
    std::string_view text = "12.5 usd";
    CHECK(mll::take_number(text) == 12.5);
    CHECK(text == " usd");

    CHECK(format_number(0) == "0");
    CHECK(format_number(-0.0) == "0");
    CHECK(format_number(0.1 + 0.2) == "0.3");
    CHECK(format_number(1234567.25) == "1,234,567.25");
    CHECK(format_number(-1234) == "-1,234");
    CHECK(format_number(999) == "999");
    CHECK(format_number(1.0 / 3) == "0.3333333333");
    CHECK(format_number(1e20) == "1e+20");
    CHECK(format_number(1e-9) == "1e-09");

    CHECK(format_money(1234.5) == "1,234.50");
    CHECK(format_money(0.999) == "1.00");
    CHECK(format_money(-20) == "-20.00");
    CHECK(format_money(0.00061234) == "0.000612");
    CHECK(mll::without_commas("1,234,567.25") == "1234567.25");
    return 0;
}
