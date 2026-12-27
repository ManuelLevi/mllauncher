// Takes the place of core/decimal.cpp, whose std::from_chars needs macOS 26.
#include "core/decimal.hpp"

#include <xlocale.h>

#include <algorithm>
#include <cerrno>
#include <cstdlib>
#include <string>

namespace mll {

std::optional<double> take_decimal(std::string_view& text) {
    // strtod also takes spaces, "+5" and "0x1F" as numbers. std::from_chars does not.
    const auto length = std::min(text.find_first_not_of("0123456789.eE+-"), text.size());
    const std::string number(text.substr(0, length));
    if (number.starts_with('+')) {
        return std::nullopt;
    }
    char* stop = nullptr;
    errno = 0;
    const double value = strtod_l(number.c_str(), &stop, LC_C_LOCALE);
    const auto used = static_cast<std::size_t>(stop - number.c_str());
    if (used == 0 || errno == ERANGE) {
        return std::nullopt;
    }
    text.remove_prefix(used);
    return value;
}

}  // namespace mll
