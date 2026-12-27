#pragma once

#include <chrono>
#include <optional>
#include <string_view>

namespace mll {

/// In degrees. North and east are positive.
struct Place {
    double latitude;
    double longitude;
};

/// The place of the main city of a time zone, from the text of the "zone.tab"
/// that comes with every time zone database. Nothing for an unknown zone.
std::optional<Place> place_of_zone(std::string_view zone_tab, std::string_view zone);

/// When the sun rises, in minutes since midnight on a clock that is `ahead` of
/// UTC. Right to a few minutes. Nothing where it does not rise that day.
std::optional<int> sunrise(std::chrono::year_month_day date, Place place,
                           std::chrono::seconds ahead);

}  // namespace mll
