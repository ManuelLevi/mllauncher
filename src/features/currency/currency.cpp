#include "features/currency/currency.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <format>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

#include "core/number.hpp"
#include "core/text.hpp"
#include "features/calculator/calculator.hpp"

namespace mll {
namespace {

struct CurrencyName {
    std::string_view name;
    std::string_view code;
};

/// Longer symbols come first, so that "r$" is not read as "$".
constexpr auto kSymbols = std::to_array<CurrencyName>({
    {"us$", "USD"},
    {"r$", "BRL"},
    {"s$", "SGD"},
    {"$", "USD"},
    {"€", "EUR"},
    {"£", "GBP"},
    {"¥", "JPY"},
    {"₹", "INR"},
});

constexpr auto kNames = std::to_array<CurrencyName>({
    {"dollar", "USD"}, {"dollars", "USD"}, {"euro", "EUR"},    {"euros", "EUR"},  {"pound", "GBP"},
    {"pounds", "GBP"}, {"dirham", "AED"},  {"dirhams", "AED"}, {"krone", "DKK"},  {"kroner", "DKK"},
    {"krona", "SEK"},  {"kronor", "SEK"},  {"franc", "CHF"},   {"francs", "CHF"}, {"real", "BRL"},
    {"reais", "BRL"},  {"yen", "JPY"},     {"yuan", "CNY"},    {"rmb", "CNY"},    {"rupee", "INR"},
    {"rupees", "INR"}, {"won", "KRW"},     {"zloty", "PLN"},   {"rand", "ZAR"},
});

constexpr std::array<std::string_view, 5> kLinkWords = {"to", "in", "into", "as", "="};
constexpr std::array<const char*, 3> kCommonTargets = {"EUR", "USD", "GBP"};

struct Request {
    double amount = 1;
    std::string from;
    std::optional<std::string> to;
};

std::optional<std::string> take_symbol(std::string_view& text) {
    for (const CurrencyName& symbol : kSymbols) {
        if (take_prefix(text, symbol.name)) {
            return std::string(symbol.code);
        }
    }
    return std::nullopt;
}

/// Reads the "k" of "100k eur" or the "m" of "2m usd".
double take_multiplier(std::string_view& text) {
    const std::string_view word = text.substr(0, text.find(' '));
    const double multiplier = word == "k" ? 1e3 : word == "m" ? 1e6 : 1;
    if (multiplier > 1) {
        text.remove_prefix(word.size());
    }
    return multiplier;
}

std::optional<std::string> find_code(std::string_view word, const ExchangeRates& rates) {
    std::string_view rest = word;
    if (auto code = take_symbol(rest); code && rest.empty()) {
        return code;
    }
    if (const auto* name = std::ranges::find(kNames, word, &CurrencyName::name);
        name != kNames.end()) {
        return std::string(name->code);
    }
    std::string code = to_upper(word);
    return rates.knows(code) ? std::optional(code) : std::nullopt;
}

std::optional<Request> read_request(std::string_view text, const ExchangeRates& rates) {
    std::vector<std::string> currencies;
    if (auto code = take_symbol(text)) {
        currencies.push_back(*std::move(code));
    }

    Request request;
    const auto amount_end = std::min(text.find_first_not_of("0123456789.,+-*/^()% "), text.size());
    const std::string_view amount_text = trim(text.substr(0, amount_end));
    text.remove_prefix(amount_end);
    if (!amount_text.empty()) {
        const auto amount = calculate(amount_text);
        if (!amount) {
            return std::nullopt;
        }
        request.amount = *amount * take_multiplier(text);
    }

    bool linked = false;
    for (const std::string_view word : split_words(text)) {
        if (std::ranges::contains(kLinkWords, word)) {
            linked = true;
        } else if (auto code = find_code(word, rates)) {
            currencies.push_back(*std::move(code));
        } else {
            return std::nullopt;
        }
    }
    // Without an amount, only "usd to eur" is clearly about money.
    const bool clear = !amount_text.empty() || (linked && currencies.size() == 2);
    if (!clear || currencies.empty() || currencies.size() > 2) {
        return std::nullopt;
    }
    request.from = currencies.front();
    if (currencies.size() == 2) {
        request.to = currencies.back();
    }
    return request;
}

std::string rates_note(const ExchangeRates& rates) {
    return std::format("Rate of {} · {}",
                       short_date(std::chrono::floor<std::chrono::days>(rates.updated())),
                       ExchangeRates::kProvider);
}

}  // namespace

std::vector<Result> currency_results(std::string_view query, const ExchangeRates& rates) {
    const std::string lower = to_lower(trim(query));
    const auto request = read_request(lower, rates);
    if (!request) {
        return {};
    }
    std::vector<std::string> targets;
    if (request->to) {
        targets.push_back(*request->to);
    } else {
        targets.assign(kCommonTargets.begin(), kCommonTargets.end());
        std::erase(targets, request->from);
    }

    std::vector<Result> results;
    for (const std::string& target : targets) {
        const auto converted = rates.convert(request->amount, request->from, target);
        if (!converted || !std::isfinite(*converted)) {
            continue;
        }
        const std::string amount = format_money(*converted);
        results.push_back({.title = amount + " " + target,
                           .detail = rates_note(rates),
                           .action = Result::Action::kCopy,
                           .value = without_commas(amount)});
    }
    return results;
}

}  // namespace mll
