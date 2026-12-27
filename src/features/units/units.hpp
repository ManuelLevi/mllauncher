#pragma once

#include <optional>
#include <string_view>

#include "core/result.hpp"

namespace mll {

/// Converts length, weight, temperature, volume, area, speed, time and data sizes:
/// "= 3.048 m" for "10 ft to m", without the "= " if the text already ends in "=".
/// Without a target, "10 ft" gives its everyday counterpart. Nothing for other text.
std::optional<Result> units_answer(std::string_view query);

}  // namespace mll
