#include "features/time_zones/time_converter.hpp"

#include <map>
#include <string>
#include <string_view>

#include "check.hpp"

namespace {

using namespace std::chrono_literals;
using std::chrono::sys_days;
using std::chrono::sys_seconds;

constexpr sys_seconds kWinterNoon = sys_days(2026y / 12 / 27) + 12h;
// New York changes its clocks on 8 March 2026 at 07:00 UTC, from UTC-5 to UTC-4.
constexpr sys_seconds kChange = sys_days(2026y / 3 / 8) + 7h;

class FakeZones final : public mll::ZoneDatabase {
  public:
    [[nodiscard]] std::vector<std::string> names() const override {
        return {"Europe/Lisbon", "Europe/London", "Asia/Dubai",      "Asia/Tokyo",
                "Asia/Kolkata",  "UTC",           "America/New_York"};
    }
    [[nodiscard]] std::string local() const override { return "Europe/Lisbon"; }
    [[nodiscard]] std::optional<std::chrono::seconds> offset(const std::string& zone,
                                                             sys_seconds when) const override {
        if (zone == "America/New_York") {
            return when >= kChange && when < sys_days(2026y / 11 / 1) + 6h ? -4h : -5h;
        }
        static const std::map<std::string, std::chrono::seconds> kFixed = {
            {"Europe/Lisbon", 0h}, {"Europe/London", 0h},        {"Asia/Dubai", 4h},
            {"Asia/Tokyo", 9h},    {"Asia/Kolkata", 5h + 30min}, {"UTC", 0h}};
        const auto found = kFixed.find(zone);
        return found == kFixed.end() ? std::nullopt : std::optional(found->second);
    }
};

}  // namespace

int main() {
    const FakeZones zones;
    const mll::TimeConverter converter(zones);
    const auto title = [&](std::string_view query, sys_seconds now = kWinterNoon) {
        const auto results = converter.results(query, now);
        return results.empty() ? "" : results.front().title;
    };
    const auto detail = [&](std::string_view query, sys_seconds now = kWinterNoon) {
        const auto results = converter.results(query, now);
        return results.empty() ? "" : results.front().detail;
    };

    // Between two places, from here, and to here.
    CHECK(title("3pm london to dubai") == "19:00 in Dubai");
    CHECK(title("15:30 in tokyo") == "00:30 in Tokyo");
    CHECK(title("9am dubai") == "05:00 in Lisbon");
    CHECK(title("3PM New York to London") == "20:00 in London");
    CHECK(detail("3pm london to dubai") == "Sunday 27 Dec · 4 h ahead · from London");
    CHECK(detail("15:30 in tokyo") == "Monday 28 Dec · 9 h ahead · from Lisbon");
    CHECK(detail("noon mumbai to utc") == "Sunday 27 Dec · 5:30 h behind · from Mumbai");
    CHECK(detail("noon uk") == "Sunday 27 Dec · same time · from UK");

    // Now.
    CHECK(title("time in new york") == "07:00 in New York");
    CHECK(title("now in dubai") == "16:00 in Dubai");
    CHECK(title("tokyo time") == "21:00 in Tokyo");
    CHECK(title("What time is it in NYC") == "07:00 in NYC");

    // Ways to write a time.
    for (const std::string_view time : {"3pm", "3 pm", "3:00pm", "15:00", "15h", "15h00"}) {
        CHECK(title(std::string(time) + " in dubai") == "19:00 in Dubai");
    }
    CHECK(title("12am in dubai") == "04:00 in Dubai");
    CHECK(title("12pm in dubai") == "16:00 in Dubai");
    CHECK(title("midnight in dubai") == "04:00 in Dubai");

    // "Today" is the day at the place the time is given for.
    const sys_seconds late = sys_days(2026y / 12 / 27) + 22h;  // Already the 28th in Tokyo.
    CHECK(detail("9am tokyo", late) == "Monday 28 Dec · 9 h behind · from Tokyo");

    // On the day the clocks change, the offset at that hour counts.
    const sys_seconds before_change = kChange - 1h;
    CHECK(title("1am new york to utc", before_change) == "06:00 in UTC");
    CHECK(title("9am new york to utc", before_change) == "13:00 in UTC");
    CHECK(title("9am new york to utc", kChange + 1h) == "13:00 in UTC");

    // Not about time.
    for (const std::string_view query :
         {"", "3pm", "15:30", "25:00 in dubai", "13pm in dubai", "3:75 in dubai", "3 in dubai",
          "3pm nowhere", "3pm london to nowhere", "time in", "time machine", "dubai", "now",
          "3pmx dubai", "3pm to", "real time", "15: in dubai"}) {
        CHECK(title(query).empty());
    }

    const auto results = converter.results("3pm london to dubai", kWinterNoon);
    CHECK(results.front().action == mll::Result::Action::kCopy);
    CHECK(results.front().value == "19:00");
    return 0;
}
