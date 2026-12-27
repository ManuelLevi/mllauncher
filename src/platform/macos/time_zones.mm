#import <Foundation/Foundation.h>

#include "platform/macos/strings.hpp"
#include "platform/time_zones.hpp"

namespace mll::platform {
namespace {

class MacZones final : public ZoneDatabase {
  public:
    [[nodiscard]] std::vector<std::string> names() const override {
        std::vector<std::string> names;
        @autoreleasepool {
            for (NSString* name in NSTimeZone.knownTimeZoneNames) {
                names.push_back(to_utf8(name));
            }
        }
        return names;
    }

    [[nodiscard]] std::string local() const override {
        @autoreleasepool {
            // The Mac may have travelled since the last time.
            [NSTimeZone resetSystemTimeZone];
            return to_utf8(NSTimeZone.systemTimeZone.name);
        }
    }

    [[nodiscard]] std::optional<std::chrono::seconds> offset(
        const std::string& zone, std::chrono::sys_seconds when) const override {
        @autoreleasepool {
            NSTimeZone* found = [NSTimeZone timeZoneWithName:to_ns(zone)];
            if (!found) {
                return std::nullopt;
            }
            const auto since_1970 = static_cast<NSTimeInterval>(when.time_since_epoch().count());
            NSDate* date = [NSDate dateWithTimeIntervalSince1970:since_1970];
            return std::chrono::seconds([found secondsFromGMTForDate:date]);
        }
    }
};

}  // namespace

const ZoneDatabase& zones() {
    static const MacZones zones;
    return zones;
}

std::optional<Place> place_of_zone(const std::string& zone) {
    @autoreleasepool {
        NSString* table = [NSString stringWithContentsOfFile:@"/usr/share/zoneinfo/zone.tab"
                                                    encoding:NSUTF8StringEncoding
                                                       error:nil];
        return table ? mll::place_of_zone(to_utf8(table), zone) : std::nullopt;
    }
}

}  // namespace mll::platform
