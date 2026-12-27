#pragma once

#include <optional>
#include <string>

#include "core/daylight.hpp"
#include "core/zone_database.hpp"

namespace mll::platform {

/// The time zones the system knows.
const ZoneDatabase& zones();

/// Where the main city of a time zone is. Nothing if the system does not know.
std::optional<Place> place_of_zone(const std::string& zone);

}  // namespace mll::platform
