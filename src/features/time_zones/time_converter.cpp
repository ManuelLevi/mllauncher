#include "features/time_zones/time_converter.hpp"

#include <algorithm>
#include <array>
#include <format>
#include <utility>

#include "core/fold.hpp"
#include "core/text.hpp"
#include "features/time_zones/place_names.hpp"

namespace mll {
namespace {

using std::chrono::days;
using std::chrono::floor;
using std::chrono::hours;
using std::chrono::minutes;
using std::chrono::seconds;
using std::chrono::sys_seconds;

constexpr std::array<std::string_view, 4> kNowPhrases = {"what time is it in ", "time in ",
                                                         "now in ", "now "};
constexpr std::string_view kTimeEnding = " time";

/// Reads one or two digits.
std::optional<int> take_small_number(std::string_view& text) {
    int value = 0;
    std::size_t count = 0;
    while (count < text.size() && count < 2 && is_digit(text[count])) {
        value = value * 10 + (text[count] - '0');
        ++count;
    }
    if (count == 0) {
        return std::nullopt;
    }
    text.remove_prefix(count);
    return value;
}

/// Reads "3pm", "3:30 pm", "15:30", "15h", "15h30", "noon" or "midnight".
std::optional<minutes> take_time(std::string_view& text) {
    std::string_view rest = text;
    minutes time = {};
    if (take_prefix(rest, "noon")) {
        time = hours(12);
    } else if (!take_prefix(rest, "midnight")) {
        auto hour = take_small_number(rest);
        if (!hour) {
            return std::nullopt;
        }
        int minute = 0;
        const bool colon = take_prefix(rest, ":");
        const bool letter_h = !colon && take_prefix(rest, "h");
        if (colon || (letter_h && !rest.empty() && is_digit(rest.front()))) {
            const auto typed = take_small_number(rest);
            if (!typed) {
                return std::nullopt;
            }
            minute = *typed;
        }
        std::string_view half = trim(rest);
        const bool am = take_prefix(half, "am");
        const bool pm = !am && take_prefix(half, "pm");
        if (am || pm) {
            if (*hour < 1 || *hour > 12) {
                return std::nullopt;
            }
            hour = *hour % 12 + (pm ? 12 : 0);
            rest = half;
        } else if (!colon && !letter_h) {
            return std::nullopt;  // A bare number could be anything.
        }
        if (*hour > 23 || minute > 59) {
            return std::nullopt;
        }
        time = hours(*hour) + minutes(minute);
    }
    if (!rest.empty() && rest.front() != ' ') {
        return std::nullopt;
    }
    text = trim(rest);
    return time;
}

/// Splits "london to dubai" in two. The first part may be empty.
std::optional<std::pair<std::string_view, std::string_view>> split_at_link(std::string_view text) {
    for (const std::string_view link : {"to ", "in "}) {
        if (take_prefix(text, link)) {
            return std::pair(std::string_view(), text);
        }
    }
    for (const std::string_view link : {" to ", " in "}) {
        if (const auto at = text.find(link); at != std::string_view::npos) {
            return std::pair(text.substr(0, at), text.substr(at + link.size()));
        }
    }
    return std::nullopt;
}

/// "4 h ahead", "5:30 h behind" or "same time".
std::string describe_difference(seconds difference) {
    if (difference == seconds::zero()) {
        return "same time";
    }
    const auto size = std::chrono::hh_mm_ss(std::chrono::abs(difference));
    const std::string length =
        size.minutes() == minutes::zero()
            ? std::format("{} h", size.hours().count())
            : std::format("{}:{:02} h", size.hours().count(), size.minutes().count());
    return length + (difference > seconds::zero() ? " ahead" : " behind");
}

/// "America/New_York" is "New York".
std::string city_of(const std::string& zone) {
    std::string city = zone.substr(zone.rfind('/') + 1);
    std::ranges::replace(city, '_', ' ');
    return city;
}

}  // namespace

TimeConverter::TimeConverter(const ZoneDatabase& zones) : zones_(zones) {
    for (const PlaceName& place : kPlaceNames) {
        add_place(std::string(place.name), std::string(place.zone));
    }
    for (const std::string& zone : zones.names()) {
        add_place(city_of(zone), zone);
    }
}

void TimeConverter::add_place(const std::string& name, const std::string& zone) {
    places_.try_emplace(fold(name).text, Place{name, zone});
}

std::optional<TimeConverter::Place> TimeConverter::find_place(std::string_view name) const {
    const auto found = places_.find(fold(name).text);
    return found == places_.end() ? std::nullopt : std::optional(found->second);
}

TimeConverter::Place TimeConverter::here() const {
    const std::string zone = zones_.local();
    return {city_of(zone), zone};
}

std::optional<TimeConverter::Request> TimeConverter::read_request(std::string_view text) const {
    for (const std::string_view phrase : kNowPhrases) {
        if (std::string_view rest = text; take_prefix(rest, phrase)) {
            const auto place = find_place(rest);
            return place ? std::optional(Request{std::nullopt, here(), *place}) : std::nullopt;
        }
    }
    if (text.ends_with(kTimeEnding)) {
        const auto place = find_place(text.substr(0, text.size() - kTimeEnding.size()));
        return place ? std::optional(Request{std::nullopt, here(), *place}) : std::nullopt;
    }

    const auto time = take_time(text);
    if (!time || text.empty()) {
        return std::nullopt;
    }
    std::optional<Place> from = here();
    std::optional<Place> to = from;
    if (const auto places = split_at_link(text)) {
        if (!places->first.empty()) {
            from = find_place(places->first);
        }
        to = find_place(places->second);
    } else {
        from = find_place(text);
    }
    return from && to ? std::optional(Request{time, *from, *to}) : std::nullopt;
}

std::optional<sys_seconds> TimeConverter::moment(const std::string& zone, minutes time_of_day,
                                                 sys_seconds now) const {
    const auto offset_now = zones_.offset(zone, now);
    if (!offset_now) {
        return std::nullopt;
    }
    const sys_seconds clock = floor<days>(now + *offset_now) + time_of_day;
    // The clocks may change later today, so look the offset up at that moment.
    const auto offset_then = zones_.offset(zone, clock - *offset_now);
    return offset_then ? std::optional(clock - *offset_then) : std::nullopt;
}

std::vector<Result> TimeConverter::results(std::string_view query, sys_seconds now) const {
    const std::string lower = to_lower(trim(query));
    const auto request = read_request(lower);
    if (!request) {
        return {};
    }
    const auto when = request->time_of_day ? moment(request->from.zone, *request->time_of_day, now)
                                           : std::optional(now);
    if (!when) {
        return {};
    }
    const auto from_offset = zones_.offset(request->from.zone, *when);
    const auto to_offset = zones_.offset(request->to.zone, *when);
    if (!from_offset || !to_offset) {
        return {};
    }
    const sys_seconds clock = *when + *to_offset;
    const std::string time = std::format("{:%H:%M}", floor<minutes>(clock));
    return {{.title = time + " in " + request->to.name,
             .detail = std::format(
                 "{:%A} {} · {} · {}", floor<days>(clock), short_date(floor<days>(clock)),
                 describe_difference(*to_offset - *from_offset), "from " + request->from.name),
             .action = Result::Action::kCopy,
             .value = time}};
}

}  // namespace mll
