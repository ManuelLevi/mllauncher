#include "features/dates/dates.hpp"

#include <string>
#include <string_view>

#include "check.hpp"

namespace {

using namespace std::chrono_literals;
using std::chrono::year_month_day;

constexpr year_month_day kSunday = 2026y / 12 / 27;

/// The answer without its "= ", or "" if the text is not about dates.
std::string answer(std::string_view query, year_month_day today = kSunday) {
    const auto result = mll::dates_answer(query, today);
    if (!result) {
        return "";
    }
    CHECK(result->title.starts_with("= "));
    CHECK(result->detail.empty());
    CHECK(result->action == mll::Result::Action::kCopy);
    return result->title.substr(2);
}

}  // namespace

int main() {
    // Adding and taking away.
    CHECK(answer("today + 45 days") == "Wednesday 10 February 2027");
    CHECK(answer("TODAY+45 Days") == "Wednesday 10 February 2027");
    CHECK(answer("tomorrow - 2 weeks") == "Monday 14 December 2026");
    CHECK(answer("tomorrow − 2 weeks") == "Monday 14 December 2026");
    CHECK(answer("25 dec + 10 days") == "Tuesday 4 January 2028");
    CHECK(answer("25 dec 2026 + 10 days") == "Monday 4 January 2027");
    CHECK(answer("today + 1 year 2 months") == "Sunday 27 February 2028");
    CHECK(answer("today + 1 year and 2 months - 1 day") == "Saturday 26 February 2028");
    CHECK(answer("friday + 1 week") == "Friday 8 January 2027");
    CHECK(answer("3 months from today") == "Saturday 27 March 2027");
    CHECK(answer("3 months from now") == "Saturday 27 March 2027");
    CHECK(answer("2 weeks before 25 dec 2026") == "Friday 11 December 2026");
    CHECK(answer("3 days after tomorrow") == "Thursday 31 December 2026");
    CHECK(answer("in 45 days") == "Wednesday 10 February 2027");
    CHECK(answer("45 days ago") == "Thursday 12 November 2026");
    CHECK(answer("1,000 days ago") == "Monday 1 April 2024");

    // Months end on their last day.
    CHECK(answer("31 jan 2026 + 1 month") == "Saturday 28 February 2026");
    CHECK(answer("31 jan 2028 + 1 month") == "Tuesday 29 February 2028");
    CHECK(answer("31 mar 2026 - 1 month") == "Saturday 28 February 2026");
    CHECK(answer("29 feb 2028 + 1 year") == "Wednesday 28 February 2029");

    // Counting.
    CHECK(answer("days until 25 dec") == "363 days");
    CHECK(answer("days until 25 dec 2026") == "-2 days");
    CHECK(answer("days until 27 dec") == "0 days");
    CHECK(answer("days until tomorrow") == "1 day");
    CHECK(answer("days until fri") == "5 days");
    CHECK(answer("weeks until 1 june") == "22.3 weeks");
    CHECK(answer("weeks until 10 jan 2027") == "2 weeks");
    CHECK(answer("months until 27 may") == "5 months");
    CHECK(answer("months until 12 jan 2027") == "0.5 months");
    CHECK(answer("years since 27 dec 2006") == "20 years");
    CHECK(answer("days since 3 mar 2024") == "1,029 days");
    CHECK(answer("days since 25 dec") == "2 days");
    CHECK(answer("days since friday") == "2 days");
    CHECK(answer("25 dec - today") == "363 days");
    CHECK(answer("today - 25 dec") == "2 days");
    CHECK(answer("5 jan - 25 dec") == "11 days");
    CHECK(answer("2026-12-25 - 2026-12-01") == "24 days");
    CHECK(answer("3 mar 2026 to 10 apr 2026") == "38 days");
    CHECK(answer("3 mar 2026 to 10 apr") == "38 days");
    CHECK(answer("3 mar to 10 apr 2026") == "38 days");
    CHECK(answer("25 dec to 5 jan") == "11 days");
    CHECK(answer("today to friday") == "5 days");

    // Days with a name. "next" and "last" never mean today.
    CHECK(answer("today") == "Sunday 27 December 2026");
    CHECK(answer("tomorrow") == "Monday 28 December 2026");
    CHECK(answer("yesterday") == "Saturday 26 December 2026");
    CHECK(answer("friday") == "Friday 1 January 2027");
    CHECK(answer("Sunday") == "Sunday 27 December 2026");
    CHECK(answer("next sunday") == "Sunday 3 January 2027");
    CHECK(answer("next friday") == "Friday 1 January 2027");
    CHECK(answer("last sunday") == "Sunday 20 December 2026");
    CHECK(answer("last monday") == "Monday 21 December 2026");

    // Ways to write a date.
    for (const std::string_view date :
         {"25 december 2026", "25 dec 2026", "December 25, 2026", "dec 25 2026",
          "25th of december 2026", "dec 25th, 2026", "25dec 2026", "2026-12-25", "25/12/2026",
          "25.12.2026", "25-12-2026", "12/25/2026"}) {
        CHECK(answer(date) == "Friday 25 December 2026");
        CHECK(answer("days since " + std::string(date)) == "2 days");
    }
    for (const std::string_view date : {"1 sept", "sep 1", "1st of september", "September 1st"}) {
        CHECK(answer("days until " + std::string(date)) == "248 days");
    }
    CHECK(answer("5/6/2026") == "Friday 5 June 2026");

    // Leap days: only in the years that have one.
    CHECK(answer("29 feb + 0 days") == "Tuesday 29 February 2028");
    CHECK(answer("days since 29 feb") == "1,032 days");
    CHECK(answer("29 feb + 0 days", 2097y / 1 / 1) == "Friday 29 February 2104");

    // Days that do not exist.
    for (const std::string_view query :
         {"30 february 2026", "30 feb + 1 day", "days until 30 feb", "29 feb 2027", "31/4/2026",
          "2/30/2026", "13/13/2026", "2026-02-30", "2026-00-10", "0/1/2026", "0 may 2026",
          "days until 32 dec"}) {
        CHECK(answer(query).empty());
    }

    // Not clearly about dates.
    for (const std::string_view query : {"",
                                         " ",
                                         "=",
                                         "+",
                                         "now",
                                         "sun",
                                         "mon",
                                         "fri",
                                         "frida",
                                         "may",
                                         "march",
                                         "december",
                                         "25 dec",
                                         "march 5",
                                         "may 2026",
                                         "next",
                                         "last",
                                         "next week",
                                         "next month",
                                         "last may",
                                         "days",
                                         "weeks",
                                         "days until",
                                         "days until may",
                                         "since friday",
                                         "in",
                                         "in 45",
                                         "in dubai",
                                         "45 days",
                                         "2 weeks",
                                         "ago",
                                         "today + 45",
                                         "today +",
                                         "today - x",
                                         "today + 1.5 weeks",
                                         "todays",
                                         "today notes",
                                         "friday-notes",
                                         "monday to friday",
                                         "mon-fri",
                                         "monday - friday",
                                         "25 dec 20",
                                         "25/12",
                                         "25/12/26",
                                         "2026/12/25",
                                         "1000-10-10",
                                         "5000-10-10",
                                         "25/12/2026 * 2",
                                         "25/12/2026/3",
                                         "2026-12-25-3",
                                         "2026-12-25 notes",
                                         "25 / 12 / 2026",
                                         "10.15.7",
                                         "10 ft to m",
                                         "3 days to h",
                                         "1 week in days",
                                         "5 m",
                                         "5m",
                                         "100k",
                                         "100 usd",
                                         "10 pounds",
                                         "10 pounds to kg",
                                         "5 pounds to eur",
                                         "3pm london to dubai",
                                         "time in tokyo",
                                         "now in dubai",
                                         "safari",
                                         "calendar",
                                         "1password",
                                         "7-zip",
                                         "5 é",
                                         "é",
                                         "today + 9999999999 days",
                                         "today + 3000000 days",
                                         "today + 12000 years",
                                         "today - 3000 years"}) {
        CHECK(answer(query).empty());
    }

    // The sums of the calculator.
    for (const std::string_view query : {"2+3*4",
                                         "(2 + 3) * 4",
                                         "10 - 4 - 3",
                                         "100 / 10 / 2",
                                         "2^3^2",
                                         "-2^2",
                                         "2^-1",
                                         "3 - -2",
                                         "0.1 + 0.2",
                                         "1,200.50 * 2",
                                         "3 x 4",
                                         "8 ÷ 2 × 3",
                                         "7 − 2",
                                         "20% of 50",
                                         "100 + 10%",
                                         "80 - 25%",
                                         "200 * 10%",
                                         "50%",
                                         "sqrt(16) + 1",
                                         "SQRT 81",
                                         "2pi",
                                         "2(3 + 4)",
                                         "42",
                                         "(42)",
                                         "pi",
                                         "2 +",
                                         "(1 + 2",
                                         "1 + 2)",
                                         "* 3",
                                         "1 / 0",
                                         "sqrt(-1)",
                                         "10^999",
                                         "2 3",
                                         "%",
                                         "x",
                                         "1000 * 1000",
                                         "1000 * 1000 = "}) {
        CHECK(answer(query).empty());
    }

    // Any text is survived.
    CHECK(answer("today", 2026y / 2 / 30).empty());
    for (const std::string_view piece :
         {"(", "-", "1", "9", " ", "today", "today + ", "1 year ", "9999 years ", "25/12/2026",
          "\xC3", "next ", "=", "days until "}) {
        std::string long_text;
        while (long_text.size() < 100'000) {
            long_text += piece;
        }
        CHECK(answer(long_text).empty());
        CHECK(answer("today + 1 day" + long_text).empty());
        CHECK(answer(long_text.substr(0, 90)).empty());
    }

    // Enter copies the date, or the number alone.
    CHECK(mll::dates_answer("today + 45 days", kSunday)->value == "Wednesday 10 February 2027");
    CHECK(mll::dates_answer("days since 3 mar 2024", kSunday)->value == "1029");
    CHECK(mll::dates_answer("days since 3 mar 2024 = ", kSunday)->title == "1,029 days");
    return 0;
}
