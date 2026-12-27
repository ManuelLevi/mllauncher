#pragma once

#include <chrono>
#include <map>
#include <optional>
#include <string>
#include <string_view>

namespace mll {

/// The value of one euro in every known currency, on one day.
class ExchangeRates {
  public:
    /// Where the rates come from: free, no account, new rates once a day.
    static constexpr std::string_view kAddress = "https://open.er-api.com/v6/latest/EUR";
    static constexpr std::string_view kProvider = "exchangerate-api.com";

    /// No rates yet.
    ExchangeRates() = default;

    /// Reads the answer of `kAddress`. Nothing if it is not complete and valid.
    static std::optional<ExchangeRates> parse(std::string_view json);

    /// `code` is a currency code in capitals, such as "EUR".
    [[nodiscard]] bool knows(const std::string& code) const { return per_euro_.contains(code); }

    /// Nothing if one of the currencies is unknown.
    [[nodiscard]] std::optional<double> convert(double amount, const std::string& from,
                                                const std::string& to) const;

    [[nodiscard]] std::chrono::sys_seconds updated() const { return updated_; }
    /// When newer rates can be fetched. Long ago if there are no rates yet.
    [[nodiscard]] std::chrono::sys_seconds next_update() const { return next_update_; }

  private:
    std::map<std::string, double> per_euro_;
    std::chrono::sys_seconds updated_;
    std::chrono::sys_seconds next_update_;
};

}  // namespace mll
