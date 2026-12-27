#pragma once

#include <chrono>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "core/result.hpp"
#include "core/zone_database.hpp"

namespace mll {

/// Converts times between places: "3pm london to dubai", "15:30 in tokyo"
/// (from here), "3pm london" (to here), "time in new york", "now in utc".
/// A time without a day means today at the place it is given for.
class TimeConverter {
  public:
    /// `zones` must outlive the converter.
    explicit TimeConverter(const ZoneDatabase& zones);

    [[nodiscard]] std::vector<Result> results(std::string_view query,
                                              std::chrono::sys_seconds now) const;

  private:
    struct Place {
        std::string name;  ///< As shown: "New York".
        std::string zone;
    };
    struct Request {
        std::optional<std::chrono::minutes> time_of_day;  ///< Empty means now.
        Place from;
        Place to;
    };

    void add_place(const std::string& name, const std::string& zone);
    [[nodiscard]] std::optional<Place> find_place(std::string_view name) const;
    [[nodiscard]] Place here() const;
    [[nodiscard]] std::optional<Request> read_request(std::string_view text) const;
    /// The moment a clock at `zone` shows `time_of_day`, today at that place.
    [[nodiscard]] std::optional<std::chrono::sys_seconds> moment(
        const std::string& zone, std::chrono::minutes time_of_day,
        std::chrono::sys_seconds now) const;

    const ZoneDatabase& zones_;
    std::map<std::string, Place, std::less<>> places_;  // By folded name.
};

}  // namespace mll
