#include "core/daylight.hpp"

#include <charconv>
#include <cmath>
#include <cstddef>
#include <numbers>

namespace mll {
namespace {

constexpr double kRadians = std::numbers::pi / 180;

/// Takes everything up to `end` from the start of `text`.
std::string_view take(std::string_view& text, char end) {
    const std::size_t length = text.find(end);
    const std::string_view taken = text.substr(0, length);
    text.remove_prefix(length == std::string_view::npos ? text.size() : length + 1);
    return taken;
}

std::optional<int> number(std::string_view digits) {
    int value = 0;
    const auto [end, error] = std::from_chars(digits.data(), digits.data() + digits.size(), value);
    if (error != std::errc() || end != digits.data() + digits.size()) {
        return std::nullopt;
    }
    return value;
}

/// Reads a sign, degrees, minutes and maybe seconds without anything between them.
std::optional<double> angle(std::string_view text, std::size_t degree_digits) {
    if (text.size() < 1 + degree_digits + 2 || (text[0] != '+' && text[0] != '-')) {
        return std::nullopt;
    }
    const auto degrees = number(text.substr(1, degree_digits));
    const auto minutes = number(text.substr(1 + degree_digits, 2));
    if (!degrees || !minutes) {
        return std::nullopt;
    }
    const double size = *degrees + *minutes / 60.0;
    return text[0] == '-' ? -size : size;
}

}  // namespace

std::optional<Place> place_of_zone(std::string_view zone_tab, std::string_view zone) {
    while (!zone_tab.empty()) {
        std::string_view line = take(zone_tab, '\n');
        take(line, '\t');  // The country.
        const std::string_view place = take(line, '\t');
        if (place.empty() || take(line, '\t') != zone) {
            continue;
        }
        const std::size_t second = place.find_first_of("+-", 1);
        if (second == std::string_view::npos) {
            return std::nullopt;
        }
        const auto latitude = angle(place.substr(0, second), 2);
        const auto longitude = angle(place.substr(second), 3);
        if (!latitude || !longitude) {
            return std::nullopt;
        }
        return Place{*latitude, *longitude};
    }
    return std::nullopt;
}

// With the "General Solar Position Calculations" of the American weather service, NOAA.
std::optional<int> sunrise(std::chrono::year_month_day date, Place place,
                           std::chrono::seconds ahead) {
    if (!date.ok()) {
        return std::nullopt;
    }
    using std::chrono::sys_days;
    const auto days = sys_days(date) - sys_days(date.year() / std::chrono::January / 1);
    const double year = 2 * std::numbers::pi / 365 * static_cast<double>(days.count());

    /// How many minutes a sundial is ahead of a clock.
    const double sundial =
        229.18 * (0.000075 + 0.001868 * std::cos(year) - 0.032077 * std::sin(year) -
                  0.014615 * std::cos(2 * year) - 0.040849 * std::sin(2 * year));
    /// How far north the sun is.
    const double north = 0.006918 - 0.399912 * std::cos(year) + 0.070257 * std::sin(year) -
                         0.006758 * std::cos(2 * year) + 0.000907 * std::sin(2 * year) -
                         0.002697 * std::cos(3 * year) + 0.00148 * std::sin(3 * year);

    // At sunrise, the middle of the sun is still a little below the horizon.
    constexpr double kSunrise = 90.833 * kRadians;
    const double latitude = place.latitude * kRadians;
    const double turn = std::cos(kSunrise) / (std::cos(latitude) * std::cos(north)) -
                        std::tan(latitude) * std::tan(north);
    if (!(turn >= -1 && turn <= 1)) {
        return std::nullopt;
    }
    constexpr double kNoon = 720;
    constexpr double kMinutesPerDegree = 4;
    const double utc =
        kNoon - kMinutesPerDegree * (place.longitude + std::acos(turn) / kRadians) - sundial;
    constexpr int kDay = 24 * 60;
    const auto local =
        static_cast<int>(std::lround(utc + static_cast<double>(ahead.count()) / 60)) % kDay;
    return local < 0 ? local + kDay : local;
}

}  // namespace mll
