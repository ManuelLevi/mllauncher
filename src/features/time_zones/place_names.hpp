#pragma once

#include <array>
#include <string_view>

namespace mll {

struct PlaceName {
    std::string_view name;
    std::string_view zone;
};

/// Places people type that are not the name of a time zone themselves.
/// "New York" or "Dubai" need no entry: they come from the system's list.
inline constexpr auto kPlaceNames = std::to_array<PlaceName>({
    // Short names for zones. They follow summer time where the place does.
    {"UTC", "UTC"},
    {"GMT", "UTC"},
    {"ET", "America/New_York"},
    {"EST", "America/New_York"},
    {"EDT", "America/New_York"},
    {"CT", "America/Chicago"},
    {"CST", "America/Chicago"},
    {"CDT", "America/Chicago"},
    {"MT", "America/Denver"},
    {"MST", "America/Denver"},
    {"MDT", "America/Denver"},
    {"PT", "America/Los_Angeles"},
    {"PST", "America/Los_Angeles"},
    {"PDT", "America/Los_Angeles"},
    {"BST", "Europe/London"},
    {"WET", "Europe/Lisbon"},
    {"CET", "Europe/Paris"},
    {"CEST", "Europe/Paris"},
    {"EET", "Europe/Athens"},
    {"GST", "Asia/Dubai"},
    {"IST", "Asia/Kolkata"},
    {"SGT", "Asia/Singapore"},
    {"HKT", "Asia/Hong_Kong"},
    {"JST", "Asia/Tokyo"},
    {"AEST", "Australia/Sydney"},

    // Countries with one time zone, or one most people mean.
    {"UK", "Europe/London"},
    {"England", "Europe/London"},
    {"Ireland", "Europe/Dublin"},
    {"Portugal", "Europe/Lisbon"},
    {"Spain", "Europe/Madrid"},
    {"France", "Europe/Paris"},
    {"Germany", "Europe/Berlin"},
    {"Italy", "Europe/Rome"},
    {"Switzerland", "Europe/Zurich"},
    {"Netherlands", "Europe/Amsterdam"},
    {"Denmark", "Europe/Copenhagen"},
    {"Sweden", "Europe/Stockholm"},
    {"Norway", "Europe/Oslo"},
    {"Finland", "Europe/Helsinki"},
    {"Greece", "Europe/Athens"},
    {"UAE", "Asia/Dubai"},
    {"India", "Asia/Kolkata"},
    {"China", "Asia/Shanghai"},
    {"Japan", "Asia/Tokyo"},
    {"South Korea", "Asia/Seoul"},
    {"Israel", "Asia/Jerusalem"},

    // Big cities that share the zone of another one.
    {"NYC", "America/New_York"},
    {"Boston", "America/New_York"},
    {"Miami", "America/New_York"},
    {"Atlanta", "America/New_York"},
    {"Washington", "America/New_York"},
    {"Philadelphia", "America/New_York"},
    {"Austin", "America/Chicago"},
    {"Dallas", "America/Chicago"},
    {"Houston", "America/Chicago"},
    {"LA", "America/Los_Angeles"},
    {"San Francisco", "America/Los_Angeles"},
    {"Seattle", "America/Los_Angeles"},
    {"Las Vegas", "America/Los_Angeles"},
    {"San Diego", "America/Los_Angeles"},
    {"Rio de Janeiro", "America/Sao_Paulo"},
    {"Porto", "Europe/Lisbon"},
    {"Barcelona", "Europe/Madrid"},
    {"Milan", "Europe/Rome"},
    {"Geneva", "Europe/Zurich"},
    {"Munich", "Europe/Berlin"},
    {"Frankfurt", "Europe/Berlin"},
    {"Hamburg", "Europe/Berlin"},
    {"Aarhus", "Europe/Copenhagen"},
    {"Edinburgh", "Europe/London"},
    {"Manchester", "Europe/London"},
    {"Abu Dhabi", "Asia/Dubai"},
    {"Doha", "Asia/Qatar"},
    {"Tel Aviv", "Asia/Jerusalem"},
    {"Mumbai", "Asia/Kolkata"},
    {"Delhi", "Asia/Kolkata"},
    {"Bangalore", "Asia/Kolkata"},
    {"Beijing", "Asia/Shanghai"},
    {"Shenzhen", "Asia/Shanghai"},
    {"Osaka", "Asia/Tokyo"},
    {"Cape Town", "Africa/Johannesburg"},
});

}  // namespace mll
