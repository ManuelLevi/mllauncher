#include "features/units/units.hpp"

#include <string>
#include <string_view>

#include "check.hpp"

namespace {

/// The answer without its "= ", or "" if the text is not about units.
std::string answer(std::string_view query) {
    const auto result = mll::units_answer(query);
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
    // Ways to ask the same thing.
    for (const std::string_view query :
         {"10 ft to m", "10 ft in m", "10ft m", "10 FT INTO M", " 10  feet  to  metres ",
          "10 foot as meter", "10' to m", "2 * 5 ft in m", "10 ft", "10ft"}) {
        CHECK(answer(query) == "3.048 m");
    }
    CHECK(answer("2 * 3 m in ft") == "19.685 ft");
    CHECK(answer("(1 + 1/2) km in m") == "1,500 m");
    CHECK(answer("1,500.5 m to km") == "1.5005 km");

    // "in" is inches, a linking word, or both.
    CHECK(answer("5 in to cm") == "12.7 cm");
    CHECK(answer("5 in in cm") == "12.7 cm");
    CHECK(answer("5 in cm") == "12.7 cm");
    CHECK(answer("30 cm in in") == "11.811 in");
    CHECK(answer("5 ft in in") == "60 in");
    CHECK(answer("5 in") == "12.7 cm");

    // Two units together. After feet, a number alone is inches.
    for (const std::string_view query :
         {"5 ft 11 in to cm", "5 ft 11 in in cm", "5 ft 11 in cm", "5ft11in to cm", "5'11\" to cm",
          "5'11 to cm", "5 feet 11 inches cm"}) {
        CHECK(answer(query) == "180.34 cm");
    }
    CHECK(answer("5 ft 11 in") == "1.8034 m");
    CHECK(answer("-5 ft 6 in to in") == "-66 in");
    CHECK(answer("1 h 30 min to s") == "5,400 s");
    CHECK(answer("11 stone 4 lb in kg") == "71.66759446 kg");
    CHECK(answer("5 pounds 3 oz") == "2.35301 kg");
    for (const std::string_view query : {"11 in 5 ft to m", "5 ft 3 kg", "5 m 20", "5 ft 13 to cm",
                                         "5 c 3 f to k", "5 ft 1,2,3 in", "5 ft 3 zz"}) {
        CHECK(answer(query).empty());
    }

    // Temperatures.
    CHECK(answer("72 f to c") == "22.2222 °C");
    CHECK(answer("-5 c in f") == "23 °F");
    CHECK(answer("-40 f in c") == "-40 °C");
    CHECK(answer("32 fahrenheit in celsius") == "0 °C");
    CHECK(answer("300 K in C") == "26.85 °C");
    for (const std::string_view query :
         {"30 c", "30c", "30 °C", "30° c", "30ºC", "30 degrees celsius", "30 deg C to F"}) {
        CHECK(answer(query) == "86 °F");
    }

    // Every kind, and without a target its everyday counterpart.
    CHECK(answer("5 m") == "16.4042 ft");
    CHECK(answer("5m to ft") == "16.4042 ft");
    CHECK(answer("70 kg") == "154.324 lb");
    CHECK(answer("1 mile") == "1.609344 km");
    CHECK(answer("500g") == "17.637 oz");
    CHECK(answer("1 t") == "2,204.62 lb");
    CHECK(answer("2 l") == "0.528344 US gal");
    CHECK(answer("1 cup in tbsp") == "16 US tbsp");
    CHECK(answer("16 tbsp to cups") == "1 US cup");
    CHECK(answer("50 cc in ml") == "50 ml");
    CHECK(answer("10 m²") == "107.639 ft²");
    CHECK(answer("10 square metres in sq ft") == "107.639 ft²");
    CHECK(answer("10 m^2 to ft2") == "107.639 ft²");
    CHECK(answer("1 cubic metre in litres") == "1,000 L");
    CHECK(answer("1 hectare in acres") == "2.47105 acres");
    CHECK(answer("100 km/h") == "62.1371 mph");
    CHECK(answer("60 miles per hour to kph") == "96.56064 km/h");
    CHECK(answer("10 m/s in km/h") == "36 km/h");
    CHECK(answer("1 knot in km per hour") == "1.852 km/h");
    CHECK(answer("90 min in h") == "1.5 h");
    CHECK(answer("1 week in days") == "7 days");
    CHECK(answer("24 h to days") == "1 day");
    CHECK(answer("1 year in days") == "365 days");

    // Data: 1000 and 1024 based, bytes and bits.
    CHECK(answer("1.5 tb in gb") == "1,500 GB");
    CHECK(answer("1 GiB in MiB") == "1,024 MiB");
    CHECK(answer("1 tib in bytes") == "1,099,511,627,776 bytes");
    CHECK(answer("1 gib in gb") == "1.073741824 GB");
    CHECK(answer("100 Mb in MB") == "12.5 MB");
    CHECK(answer("100 mb in Mb") == "800 Mbit");
    CHECK(answer("100 MB in gb") == "0.1 GB");
    CHECK(answer("1 Gib in Mib") == "1,024 Mibit");
    CHECK(answer("8 megabits to megabytes") == "1 MB");
    CHECK(answer("8 bits in bytes") == "1 byte");

    // The US and the UK have their own gallons, pints, fluid ounces and tons.
    CHECK(answer("1 gallon in l") == "3.785411784 L (US)");
    CHECK(answer("1 us gallon in l") == "3.785411784 L");
    CHECK(answer("1 uk gallon in l") == "4.54609 L");
    CHECK(answer("1 imperial pint") == "568.26125 ml");
    CHECK(answer("1 pint") == "473.176473 ml (US)");
    CHECK(answer("1 uk gallon in pints") == "8 UK pt");
    CHECK(answer("1 gallon in uk pints") == "8 UK pt");
    CHECK(answer("1 us gallon in uk gallons") == "0.832674 UK gal");
    CHECK(answer("1 pint in fl oz") == "16 US fl oz");
    CHECK(answer("1 uk pint in fluid ounces") == "20 UK fl oz");
    CHECK(answer("2 tons in kg") == "1,814.36948 kg (US)");
    CHECK(answer("2 tonnes in kg") == "2,000 kg");
    CHECK(answer("5 us m to ft").empty());

    // Pounds are weight only with another weight. Alone they are money.
    CHECK(answer("10 pounds to kg") == "4.5359237 kg");
    CHECK(answer("10 kg in pounds") == "22.0462 lb");
    CHECK(answer("10 lb") == "4.5359237 kg");

    // Exact, or about six digits. Whole digits are never lost.
    CHECK(answer("1 m in ft") == "3.28084 ft");
    CHECK(answer("1 cm in km") == "0.00001 km");
    CHECK(answer("123456789 cm in ft") == "4,050,420 ft");
    CHECK(answer("0 m in ft") == "0 ft");
    CHECK(answer("10^20 km in m") == "1e+23 m");

    // Not clearly about units.
    for (const std::string_view query : {"",
                                         " ",
                                         "=",
                                         "m",
                                         "ft",
                                         "in",
                                         "to",
                                         "10",
                                         "10 ft to",
                                         "10 ft to zz",
                                         "10 ft x",
                                         "ft to m",
                                         "10 ft to kg",
                                         "5 kg in litres",
                                         "8 oz in ml",
                                         "10 m in m",
                                         "5m",
                                         "100m",
                                         "5M",
                                         "100k",
                                         "2.5m",
                                         "5g",
                                         "4g",
                                         "3d",
                                         "3ds",
                                         "1st",
                                         "21st",
                                         "1 st",
                                         "12 pt",
                                         "10 min",
                                         "5 s",
                                         "3 days",
                                         "100 mb",
                                         "300 k",
                                         "10 pounds",
                                         "5 pounds to eur",
                                         "£5 in kg",
                                         "100 usd",
                                         "5m usd",
                                         "100 usd to eur",
                                         "3pm london to dubai",
                                         "15h in dubai",
                                         "time in tokyo",
                                         "safari",
                                         "1password",
                                         "7-zip",
                                         "2do",
                                         "march",
                                         "may",
                                         "sun",
                                         "friday",
                                         "today",
                                         "in 45 days",
                                         "45 days ago",
                                         "days until 25 dec",
                                         "3 months from today",
                                         "25/12/2026",
                                         "2026-12-25",
                                         "25 dec + 10 days",
                                         "30 °",
                                         "°",
                                         "''",
                                         "5 cmé",
                                         "5 é",
                                         "1 / 0 m to ft",
                                         "10^999 m to ft"}) {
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
    for (const std::string_view piece :
         {"(", "-", "1", "9", "m", " ", "5 ft ", "1 m to ", "\xC3", "°", "'", "1'", "=", "^"}) {
        std::string long_text;
        while (long_text.size() < 100'000) {
            long_text += piece;
        }
        CHECK(answer(long_text).empty());
        CHECK(answer("5 m to ft" + long_text).empty() || piece == "=");
        const std::string shorter = long_text.substr(0, 90);
        CHECK(answer(shorter).empty());
    }

    // Enter copies the number alone.
    const auto result = mll::units_answer("2 km to m");
    CHECK(result->title == "= 2,000 m");
    CHECK(result->value == "2000");
    CHECK(mll::units_answer("2 km to m = ")->title == "2,000 m");
    return 0;
}
