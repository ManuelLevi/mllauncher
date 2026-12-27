#include "core/number.hpp"

#include <algorithm>
#include <cmath>
#include <format>

#include "core/decimal.hpp"
#include "core/text.hpp"

namespace mll {
namespace {

constexpr int kMeaningfulDigits = 12;
constexpr int kMaxDecimals = 10;
constexpr double kTooLong = 1e15;
constexpr double kTooSmall = 1e-6;
constexpr double kSmallestMoney = 0.01;
constexpr std::size_t kGroup = 3;

/// The sign between the whole part and the decimals, or '\0' if there is none.
char decimal_sign(std::string_view digits) {
    const auto dots = std::ranges::count(digits, '.');
    const auto commas = std::ranges::count(digits, ',');
    if (dots > 0 && commas > 0) {
        return digits.rfind('.') > digits.rfind(',') ? '.' : ',';
    }
    if (dots == 1) {
        return '.';
    }
    if (commas == 1) {
        const auto comma = digits.find(',');
        const bool thousands = digits.size() - comma - 1 == kGroup && comma >= 1 &&
                               comma <= kGroup && digits.front() != '0';
        return thousands ? '\0' : ',';
    }
    return '\0';
}

/// "1,234,567" to "1234567". Fails if a group does not have three digits.
std::optional<std::string> join_thousands(std::string_view whole) {
    std::string joined;
    std::size_t group = 0;
    bool grouped = false;
    for (const char c : whole) {
        if (is_digit(c)) {
            joined.push_back(c);
            ++group;
            continue;
        }
        if (group == 0 || group > kGroup || (grouped && group != kGroup)) {
            return std::nullopt;
        }
        grouped = true;
        group = 0;
    }
    if (grouped && group != kGroup) {
        return std::nullopt;
    }
    return joined;
}

std::string remove_trailing_zeros(std::string text) {
    if (text.contains('.')) {
        text.erase(text.find_last_not_of('0') + 1);
        if (text.ends_with('.')) {
            text.pop_back();
        }
    }
    return text == "-0" ? "0" : text;
}

std::string add_commas(std::string text) {
    const std::size_t first = text.starts_with('-') ? 1 : 0;
    std::size_t end = std::min(text.find('.'), text.size());
    while (end > first + kGroup) {
        end -= kGroup;
        text.insert(end, ",");
    }
    return text;
}

int digits_before_point(double value) {
    return value < 1 ? 1 : static_cast<int>(std::log10(value)) + 1;
}

}  // namespace

std::optional<double> take_number(std::string_view& text) {
    const auto end = std::min(text.find_first_not_of("0123456789.,"), text.size());
    const std::string_view digits = text.substr(0, end);
    if (std::ranges::none_of(digits, is_digit)) {
        return std::nullopt;
    }
    const char sign = decimal_sign(digits);
    const auto point = sign == '\0' ? digits.size() : digits.rfind(sign);
    auto number = join_thousands(digits.substr(0, point));
    if (!number) {
        return std::nullopt;
    }
    if (point < digits.size()) {
        const std::string_view decimals = digits.substr(point + 1);
        if (!std::ranges::all_of(decimals, is_digit)) {
            return std::nullopt;
        }
        number->append(".").append(decimals);
    }
    std::string_view rest = *number;
    const auto value = take_decimal(rest);
    if (!value || !rest.empty()) {
        return std::nullopt;
    }
    text.remove_prefix(end);
    return value;
}

std::string format_number(double value) {
    const double size = std::abs(value);
    if (size >= kTooLong || (size > 0 && size < kTooSmall)) {
        return std::format("{:.{}g}", value, kMaxDecimals);
    }
    const int decimals = std::clamp(kMeaningfulDigits - digits_before_point(size), 0, kMaxDecimals);
    return add_commas(remove_trailing_zeros(std::format("{:.{}f}", value, decimals)));
}

std::string format_money(double value) {
    const double size = std::abs(value);
    if (size >= kTooLong || (size > 0 && size < kSmallestMoney)) {
        return std::format("{:.3g}", value);
    }
    return add_commas(std::format("{:.2f}", value));
}

std::string without_commas(std::string text) {
    std::erase(text, ',');
    return text;
}

}  // namespace mll
