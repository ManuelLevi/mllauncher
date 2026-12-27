#pragma once

#include <chrono>
#include <optional>
#include <string>
#include <vector>

namespace mll {

/// What the system knows about time zones. Zones have names like "Europe/Lisbon".
class ZoneDatabase {
  public:
    virtual ~ZoneDatabase() = default;

    [[nodiscard]] virtual std::vector<std::string> names() const = 0;
    /// The zone this computer is in now.
    [[nodiscard]] virtual std::string local() const = 0;
    /// How far ahead of UTC a zone is at a moment. Nothing for an unknown zone.
    [[nodiscard]] virtual std::optional<std::chrono::seconds> offset(
        const std::string& zone, std::chrono::sys_seconds when) const = 0;
};

}  // namespace mll
