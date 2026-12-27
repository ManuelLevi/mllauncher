#include "core/daylight.hpp"

#include <cstdlib>
#include <string_view>

#include "check.hpp"

namespace {

using namespace std::chrono_literals;
using mll::Place;
using std::chrono::year_month_day;

constexpr std::string_view kZones =
    "# A comment\twith\ttabs\n"
    "PT\t+3843-00908\tEurope/Lisbon\tPortugal (mainland)\n"
    "SG\t+0117+10351\tAsia/Singapore\n"
    "US\t+404251-0740023\tAmerica/New_York\tEastern (most areas)\n"
    "AU\t-3352+15113\tAustralia/Sydney\tNew South Wales (most areas)\n"
    "XX\t+99\tBroken/One\n"
    "XX\t+ab12+00000\tBroken/Two\n"
    "NO\t+5955+01045\tEurope/Oslo";

bool near(double a, double b) { return a - b < 0.01 && b - a < 0.01; }

void test_places() {
    const auto is = [](std::string_view zone, double latitude, double longitude) {
        const auto place = mll::place_of_zone(kZones, zone);
        return place && near(place->latitude, latitude) && near(place->longitude, longitude);
    };
    CHECK(is("Europe/Lisbon", 38.717, -9.133));
    CHECK(is("Asia/Singapore", 1.283, 103.85));
    CHECK(is("America/New_York", 40.7, -74));
    CHECK(is("Australia/Sydney", -33.867, 151.217));
    CHECK(is("Europe/Oslo", 59.917, 10.75));  // The last line, without an end.
    for (const std::string_view unknown : {"", "Europe", "Broken/One", "Broken/Two", "with"}) {
        CHECK(!mll::place_of_zone(kZones, unknown));
    }
    CHECK(!mll::place_of_zone("", "Europe/Lisbon"));
}

void test_sunrise() {
    const auto is = [](year_month_day date, Place place, std::chrono::seconds ahead,
                       std::chrono::minutes expected) {
        const auto found = mll::sunrise(date, place, ahead);
        return found && std::abs(*found - static_cast<int>(expected.count())) <= 3;
    };
    constexpr year_month_day kSummer = 2026y / 6 / 21;
    constexpr year_month_day kWinter = 2026y / 12 / 21;
    CHECK(is(kWinter, {38.72, -9.14}, 0h, 7h + 51min));  // Lisbon
    CHECK(is(kSummer, {38.72, -9.14}, 1h, 6h + 12min));
    CHECK(is(kSummer, {51.51, -0.13}, 1h, 4h + 43min));  // London
    CHECK(is(kWinter, {51.51, -0.13}, 0h, 8h + 4min));
    CHECK(is(kSummer, {40.71, -74.01}, -4h, 5h + 25min));   // New York
    CHECK(is(kWinter, {55.68, 12.57}, 1h, 8h + 37min));     // Copenhagen
    CHECK(is(kWinter, {-33.87, 151.21}, 11h, 5h + 41min));  // Sydney
    CHECK(!mll::sunrise(kWinter, {69.65, 18.96}, 1h));      // Tromso: no sunrise at all
    CHECK(!mll::sunrise(kSummer, {69.65, 18.96}, 2h));      // and no sunset either.
    CHECK(!mll::sunrise(2026y / 2 / 30, {38.72, -9.14}, 0h));

    // Always a time of the day, wherever it is.
    for (int day = 0; day < 366; ++day) {
        const year_month_day date = std::chrono::sys_days(2028y / 1 / 1) + std::chrono::days(day);
        for (int latitude = -90; latitude <= 90; latitude += 15) {
            for (int zone = -12; zone <= 14; ++zone) {
                const Place place = {static_cast<double>(latitude), zone * 15.0};
                const auto found = mll::sunrise(date, place, std::chrono::hours(zone));
                CHECK(!found || (*found >= 0 && *found < 24 * 60));
            }
        }
    }
}

}  // namespace

int main() {
    test_places();
    test_sunrise();
}
