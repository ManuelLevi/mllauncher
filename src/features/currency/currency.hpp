#pragma once

#include <string_view>
#include <vector>

#include "core/result.hpp"
#include "features/currency/exchange_rates.hpp"

namespace mll {

/// Converts money: "100 usd to eur", "$20 in aed", "100k eur to usd",
/// "2 * 50 pounds to dollars", "usd to eur". Without a target, "100 usd" shows a few common
/// currencies.
std::vector<Result> currency_results(std::string_view query, const ExchangeRates& rates);

}  // namespace mll
