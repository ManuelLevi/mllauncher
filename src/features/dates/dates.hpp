#pragma once

#include <chrono>
#include <optional>
#include <string_view>

#include "core/result.hpp"

namespace mll {

/// Works out days: "= Wednesday 10 February 2027" for "today + 45 days", "= 45 days" for
/// "days until 10 feb", without the "= " if the text already ends in "=". A date without a
/// year is the next one that comes, or the last one when looking back. Nothing for other text.
std::optional<Result> dates_answer(std::string_view query, std::chrono::year_month_day today);

}  // namespace mll
