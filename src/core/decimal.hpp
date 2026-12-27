#pragma once

#include <optional>
#include <string_view>

namespace mll {

/// Reads a plain number such as "12.5" or "4e-3" at the start of `text` and
/// removes it from there. The decimal sign is always a dot. Nothing if there is
/// no number or it is too large or too small to hold.
std::optional<double> take_decimal(std::string_view& text);

}  // namespace mll
