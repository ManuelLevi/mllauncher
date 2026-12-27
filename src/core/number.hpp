#pragma once

#include <optional>
#include <string>
#include <string_view>

namespace mll {

/// Reads a number at the start of `text` and removes it from there.
/// Understands "1234.5", "1,234.5", "1.234,5" and "0,5". One comma followed by
/// exactly three digits separates thousands: "1,500" is 1500.
std::optional<double> take_number(std::string_view& text);

/// For people: "1,234.5". At most 12 meaningful digits, no zeros at the end.
std::string format_number(double value);

/// For people: "1,234.50". Tiny amounts keep enough digits to be useful.
std::string format_money(double value);

/// For the clipboard: the same text without the commas.
std::string without_commas(std::string text);

}  // namespace mll
