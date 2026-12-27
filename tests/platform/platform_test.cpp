// Asks the real system. Opens nothing and uses no internet.
#include <algorithm>
#include <string>

#include "check.hpp"
#include "features/time_zones/place_names.hpp"
#include "features/time_zones/time_converter.hpp"
#include "platform/apps.hpp"
#include "platform/time_zones.hpp"

int main() {
    using namespace std::chrono_literals;
    using std::chrono::sys_days;
    namespace platform = mll::platform;

    const auto apps = platform::installed_apps();
    CHECK(std::ranges::any_of(apps,
                              [](const auto& app) { return app.result.value.contains("Finder"); }));
    CHECK(std::ranges::all_of(apps, [](const auto& app) { return !app.result.title.empty(); }));
    CHECK(std::ranges::any_of(platform::open_apps(),
                              [](const std::string& path) { return path.ends_with(".app"); }));
    CHECK(std::filesystem::exists(platform::ui_font()));

    const mll::ZoneDatabase& zones = platform::zones();
    const auto winter = sys_days(2026y / 1 / 15) + 12h;
    const auto summer = sys_days(2026y / 7 / 15) + 12h;
    CHECK(zones.offset("Europe/London", winter) == 0h);
    CHECK(zones.offset("Europe/London", summer) == 1h);
    CHECK(zones.offset("America/New_York", winter) == -5h);
    CHECK(zones.offset("Asia/Dubai", summer) == 4h);
    CHECK(!zones.offset("Nowhere/Nothing", winter));
    CHECK(zones.offset(zones.local(), winter).has_value());

    const auto lisbon = platform::place_of_zone("Europe/Lisbon");
    CHECK(lisbon && lisbon->latitude > 38 && lisbon->latitude < 39 && lisbon->longitude < -9);
    CHECK(!platform::place_of_zone("Nowhere/Nothing"));

    // Every place we list leads to a zone the system knows.
    for (const mll::PlaceName& place : mll::kPlaceNames) {
        CHECK(zones.offset(std::string(place.zone), winter).has_value());
    }

    const mll::TimeConverter converter(zones);
    CHECK(converter.results("3pm london to dubai", winter).front().title == "19:00 in Dubai");
    CHECK(converter.results("3pm london to dubai", summer).front().title == "18:00 in Dubai");
    CHECK(converter.results("9am singapore to copenhagen", winter).front().title ==
          "02:00 in Copenhagen");
    return 0;
}
