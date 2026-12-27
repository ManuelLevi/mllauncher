#include "features/currency/exchange_rates.hpp"

#include <algorithm>
#include <charconv>
#include <cmath>
#include <cstdint>
#include <system_error>

#include "core/decimal.hpp"

namespace mll {
namespace {

constexpr std::size_t kCodeLength = 3;

/// Reads just the JSON this service sends: names in quotes, numbers, `{}`, `:` and `,`.
class JsonReader {
  public:
    explicit JsonReader(std::string_view text) : rest_(text) {}

    /// Moves to right after `"name":`. Returns false if it is missing.
    bool go_to(std::string_view name) {
        for (auto at = rest_.find(name); at != std::string_view::npos;
             at = rest_.find(name, at + 1)) {
            const bool quoted =
                at > 0 && rest_[at - 1] == '"' && rest_.substr(at + name.size()).starts_with('"');
            if (quoted) {
                rest_.remove_prefix(at + name.size() + 1);
                return take(':');
            }
        }
        return false;
    }

    bool take(char wanted) {
        skip_spaces();
        if (!rest_.starts_with(wanted)) {
            return false;
        }
        rest_.remove_prefix(1);
        return true;
    }

    std::optional<std::string> take_text() {
        if (!take('"')) {
            return std::nullopt;
        }
        const auto end = rest_.find('"');
        if (end == std::string_view::npos) {
            return std::nullopt;
        }
        std::string text(rest_.substr(0, end));
        rest_.remove_prefix(end + 1);
        return text;
    }

    std::optional<std::int64_t> take_integer() {
        skip_spaces();
        std::int64_t number = 0;
        const auto [stop, error] =
            std::from_chars(rest_.data(), rest_.data() + rest_.size(), number);
        if (error != std::errc()) {
            return std::nullopt;
        }
        rest_.remove_prefix(static_cast<std::size_t>(stop - rest_.data()));
        return number;
    }

    std::optional<double> take_number() {
        skip_spaces();
        return take_decimal(rest_);
    }

  private:
    void skip_spaces() {
        rest_.remove_prefix(std::min(rest_.find_first_not_of(" \t\r\n"), rest_.size()));
    }

    std::string_view rest_;
};

std::optional<std::chrono::sys_seconds> read_time(std::string_view json, std::string_view name) {
    JsonReader reader(json);
    if (!reader.go_to(name)) {
        return std::nullopt;
    }
    const auto seconds = reader.take_integer();
    if (!seconds) {
        return std::nullopt;
    }
    return std::chrono::sys_seconds(std::chrono::seconds(*seconds));
}

}  // namespace

std::optional<ExchangeRates> ExchangeRates::parse(std::string_view json) {
    ExchangeRates rates;
    const auto updated = read_time(json, "time_last_update_unix");
    const auto next_update = read_time(json, "time_next_update_unix");
    if (!updated || !next_update) {
        return std::nullopt;
    }
    rates.updated_ = *updated;
    rates.next_update_ = *next_update;

    JsonReader reader(json);
    if (!reader.go_to("rates") || !reader.take('{')) {
        return std::nullopt;
    }
    do {
        const auto code = reader.take_text();
        if (!code || code->size() != kCodeLength || !reader.take(':')) {
            return std::nullopt;
        }
        const auto rate = reader.take_number();
        if (!rate || !std::isfinite(*rate) || *rate <= 0) {
            return std::nullopt;
        }
        rates.per_euro_[*code] = *rate;
    } while (reader.take(','));

    // Any other base would make every conversion wrong.
    const auto euro = rates.per_euro_.find("EUR");
    if (!reader.take('}') || euro == rates.per_euro_.end() || euro->second != 1) {
        return std::nullopt;
    }
    return rates;
}

std::optional<double> ExchangeRates::convert(double amount, const std::string& from,
                                             const std::string& to) const {
    const auto source = per_euro_.find(from);
    const auto target = per_euro_.find(to);
    if (source == per_euro_.end() || target == per_euro_.end()) {
        return std::nullopt;
    }
    return amount / source->second * target->second;
}

}  // namespace mll
