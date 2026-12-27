#pragma once

#include <chrono>
#include <functional>
#include <optional>
#include <string>

#include "features/currency/exchange_rates.hpp"
#include "platform/download.hpp"

namespace mll {

/// Keeps the exchange rates on the disk and fetches new ones when they are out
/// of date, about once a day. What the user types is never sent anywhere.
class RatesKeeper {
  public:
    using Download = std::function<void(
        const std::string& address, std::function<void(std::optional<std::string> text)> on_done)>;

    /// `data_folder` ends with "/".
    explicit RatesKeeper(const std::string& data_folder, Download download = platform::download);

    /// Reads the rates saved last time, if there are any.
    void load();

    /// Returns at once. Calls `on_change` later if new rates arrive.
    /// The keeper must still exist then.
    void update_if_old(std::function<void()> on_change);

    [[nodiscard]] const ExchangeRates& rates() const { return rates_; }

  private:
    /// Returns true if `json` holds good rates.
    bool receive(const std::optional<std::string>& json);

    std::string file_;
    Download download_;
    ExchangeRates rates_;
    std::chrono::sys_seconds next_try_;
};

}  // namespace mll
