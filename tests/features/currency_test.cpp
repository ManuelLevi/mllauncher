#include "features/currency/currency.hpp"

#include <string>
#include <string_view>
#include <vector>

#include "check.hpp"

namespace {

using mll::ExchangeRates;
using Titles = std::vector<std::string>;

// Made-up rates that are easy to check by head. Updated on 27 December 2026.
constexpr std::string_view kJson = R"({
  "result": "success",
  "time_last_update_unix": 1798329751,
  "time_next_update_unix": 1798417421,
  "base_code": "EUR",
  "rates": {"EUR": 1, "USD": 2, "GBP": 0.5, "AED": 8, "DKK": 10, "BRL": 4.0e0}
})";

Titles convert(std::string_view query, const ExchangeRates& rates) {
    Titles titles;
    for (const mll::Result& result : mll::currency_results(query, rates)) {
        titles.push_back(result.title);
    }
    return titles;
}

std::string replaced(std::string text, std::string_view from, std::string_view to) {
    const auto at = text.find(from);
    CHECK(at != std::string::npos);
    return text.replace(at, from.size(), to);
}

}  // namespace

int main() {
    const auto parsed = ExchangeRates::parse(kJson);
    CHECK(parsed.has_value());
    const ExchangeRates& rates = *parsed;
    CHECK(rates.updated().time_since_epoch().count() == 1798329751);
    CHECK(rates.next_update().time_since_epoch().count() == 1798417421);

    // Codes, names and symbols, in any case.
    CHECK((convert("100 usd to eur", rates) == Titles{"50.00 EUR"}));
    CHECK((convert("100 USD in Euros", rates) == Titles{"50.00 EUR"}));
    CHECK((convert("$20 in aed", rates) == Titles{"80.00 AED"}));
    CHECK((convert("20€ to £", rates) == Titles{"10.00 GBP"}));
    CHECK((convert("r$ 8 = $", rates) == Titles{"4.00 USD"}));
    CHECK((convert("5 pounds dirhams", rates) == Titles{"80.00 AED"}));
    CHECK((convert("usd to dkk", rates) == Titles{"5.00 DKK"}));

    // Amounts can be sums or short forms.
    CHECK((convert("2 * 50 usd to eur", rates) == Titles{"50.00 EUR"}));
    CHECK((convert("1,500.50 eur to usd", rates) == Titles{"3,001.00 USD"}));
    CHECK((convert("100k eur to usd", rates) == Titles{"200,000.00 USD"}));
    CHECK((convert("$2m to eur", rates) == Titles{"1,000,000.00 EUR"}));
    CHECK(convert("9^323 k usd to eur", rates).empty());  // Too much for any computer.

    // Without a target: the common ones, except the one typed.
    CHECK((convert("100 usd", rates) == Titles{"50.00 EUR", "25.00 GBP"}));
    CHECK((convert("10 dkk", rates) == Titles{"1.00 EUR", "2.00 USD", "0.50 GBP"}));

    // Not about money.
    for (const std::string_view query : {"", "usd", "euro truck", "100", "100 usd to", "100 zzz",
                                         "to", "real player", "1 / 0 usd", "1 usd eur gbp"}) {
        const Titles titles = convert(query, rates);
        CHECK(titles.empty() || query == "100 usd to");
    }
    CHECK(convert("100 usd to eur", ExchangeRates()).empty());

    // The day of the rate is shown, and Enter copies a plain number.
    const auto results = mll::currency_results("1000 eur to usd", rates);
    CHECK(results.size() == 1);
    CHECK(results.front().detail == "Rate of 27 Dec · exchangerate-api.com");
    CHECK(results.front().action == mll::Result::Action::kCopy);
    CHECK(results.front().value == "2000.00");

    // Broken or unexpected answers from the service are refused.
    const std::string json(kJson);
    for (std::size_t length = 0; length < json.rfind('}') - 1; ++length) {
        CHECK(!ExchangeRates::parse(json.substr(0, length)));
    }
    CHECK(!ExchangeRates::parse(replaced(json, "\"USD\": 2", "\"USD\": -2")));
    CHECK(!ExchangeRates::parse(replaced(json, "\"USD\": 2", "\"USD\": \"2\"")));
    CHECK(!ExchangeRates::parse(replaced(json, "\"USD\": 2", "\"DOLLAR\": 2")));
    CHECK(!ExchangeRates::parse(replaced(json, "\"EUR\": 1", "\"EUR\": 3")));
    CHECK(!ExchangeRates::parse(replaced(json, "time_next", "time_other")));
    return 0;
}
