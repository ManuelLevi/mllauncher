#include "features/calculator/calculator.hpp"

#include <string>
#include <string_view>

#include "check.hpp"

namespace {

/// The answer without its "= ", or "" if the text is not a sum.
std::string answer(std::string_view query) {
    const auto result = mll::calculator_answer(query);
    if (!result) {
        return "";
    }
    CHECK(result->title.starts_with("= "));
    return result->title.substr(2);
}

}  // namespace

int main() {
    // The usual order: brackets, powers, times and divide, plus and minus.
    CHECK(answer("2+3*4") == "14");
    CHECK(answer("(2 + 3) * 4") == "20");
    CHECK(answer("10 - 4 - 3") == "3");
    CHECK(answer("100 / 10 / 2") == "5");
    CHECK(answer("2^3^2") == "512");
    CHECK(answer("-2^2") == "-4");
    CHECK(answer("2^-1") == "0.5");
    CHECK(answer("3 - -2") == "5");
    CHECK(answer("0.1 + 0.2") == "0.3");
    CHECK(answer("1,200.50 * 2") == "2,401");
    CHECK(answer("3 x 4") == "12");
    CHECK(answer("8 ÷ 2 × 3") == "12");
    CHECK(answer("7 − 2") == "5");

    // Percentages.
    CHECK(answer("20% of 50") == "10");
    CHECK(answer("100 + 10%") == "110");
    CHECK(answer("80 - 25%") == "60");
    CHECK(answer("200 * 10%") == "20");
    CHECK(answer("50%") == "0.5");

    // Functions, constants and hidden multiplications.
    CHECK(answer("sqrt(16) + 1") == "5");
    CHECK(answer("SQRT 81") == "9");
    CHECK(answer("2pi") == "6.2831853072");
    CHECK(answer("2(3 + 4)") == "14");

    // Not sums, unfinished sums, and sums without an answer.
    for (const std::string_view query :
         {"", " ", "42", "(42)", "pi", "safari", "7-zip", "1password", "2 +", "(1 + 2", "1 + 2)",
          "* 3", "1 / 0", "sqrt(-1)", "10^999", "2 3", "%", "x"}) {
        CHECK(answer(query).empty());
    }

    // Too many brackets are refused, not crashed on.
    CHECK(answer(std::string(100'000, '(')).empty());
    CHECK(answer(std::string(100'000, '-') + "1").empty());

    // The answer follows the sum. Enter copies it in a form other apps can read.
    const auto result = mll::calculator_answer("1000 * 1000");
    CHECK(result->title == "= 1,000,000");
    CHECK(result->action == mll::Result::Action::kCopy);
    CHECK(result->value == "1000000");
    CHECK(mll::calculator_answer("1000 * 1000 = ")->title == "1,000,000");
    CHECK(mll::calculate("42") == 42);
    return 0;
}
