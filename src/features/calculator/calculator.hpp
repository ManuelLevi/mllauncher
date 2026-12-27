#pragma once

#include <optional>
#include <string_view>

#include "core/result.hpp"

namespace mll {

/// Works out + - * / ^, brackets, percentages ("20% of 50", "100 + 10%"),
/// sqrt() and pi. Nothing if the text is not a complete sum, or has no answer.
/// A plain number counts as a sum.
std::optional<double> calculate(std::string_view text);

/// The answer to a sum, written to follow it: "= 70", or "70" if the sum already
/// ends in "=". Nothing for a plain number or other text.
std::optional<Result> calculator_answer(std::string_view query);

}  // namespace mll
