#include "features/calculator/calculator.hpp"

#include <algorithm>
#include <cmath>
#include <initializer_list>
#include <numbers>
#include <string>

#include "core/number.hpp"
#include "core/text.hpp"

namespace mll {
namespace {

/// Deeper brackets are refused, so that no typed text can exhaust the stack.
constexpr int kMaxDepth = 100;

/// Reads a sum from left to right. Each function handles one level, from the
/// operators that bind least to the ones that bind most.
class Parser {
  public:
    explicit Parser(std::string_view text) : rest_(text) {}

    std::optional<double> parse() {
        const auto value = sum();
        skip_spaces();
        if (!value || !rest_.empty() || !std::isfinite(value->number())) {
            return std::nullopt;
        }
        return value->number();
    }

    /// True once something was worked out, rather than just one number read.
    [[nodiscard]] bool has_operation() const { return has_operation_; }

  private:
    struct Value {
        double amount = 0;
        bool is_percent = false;

        [[nodiscard]] double number() const { return is_percent ? amount / 100 : amount; }
    };
    using MaybeValue = std::optional<Value>;

    void skip_spaces() {
        rest_.remove_prefix(std::min(rest_.find_first_not_of(' '), rest_.size()));
    }

    bool take(std::string_view token) {
        skip_spaces();
        return take_prefix(rest_, token);
    }

    bool take_operator(std::initializer_list<std::string_view> tokens) {
        for (const std::string_view token : tokens) {
            if (take(token)) {
                has_operation_ = true;
                return true;
            }
        }
        return false;
    }

    MaybeValue sum() {
        MaybeValue left = product();
        while (left) {
            const bool plus = take_operator({"+"});
            if (!plus && !take_operator({"-", "−"})) {
                break;
            }
            const MaybeValue right = product();
            if (!right) {
                return std::nullopt;
            }
            // "100 + 10%" adds ten percent of 100.
            const double step =
                right->is_percent ? left->number() * right->number() : right->number();
            left = Value{left->number() + (plus ? step : -step)};
        }
        return left;
    }

    MaybeValue product() {
        MaybeValue left = signed_power();
        while (left) {
            const bool times = take_operator({"*", "×", "x", "of "}) || at_hidden_times();
            if (!times && !take_operator({"/", "÷"})) {
                break;
            }
            const MaybeValue right = signed_power();
            if (!right) {
                return std::nullopt;
            }
            left =
                Value{times ? left->number() * right->number() : left->number() / right->number()};
        }
        return left;
    }

    /// "2(3 + 4)" and "2pi" multiply without a sign.
    bool at_hidden_times() {
        skip_spaces();
        if (!rest_.starts_with('(') && !rest_.starts_with("pi") && !rest_.starts_with("sqrt")) {
            return false;
        }
        has_operation_ = true;
        return true;
    }

    MaybeValue signed_power() {
        if (++depth_ > kMaxDepth) {
            return std::nullopt;
        }
        MaybeValue value;
        if (take("-") || take("−")) {
            value = signed_power();
            if (value) {
                value->amount = -value->amount;
            }
        } else {
            value = power();
        }
        --depth_;
        return value;
    }

    MaybeValue power() {
        const MaybeValue base = percent();
        if (!base || !take_operator({"^"})) {
            return base;
        }
        const MaybeValue exponent = signed_power();
        if (!exponent) {
            return std::nullopt;
        }
        return Value{std::pow(base->number(), exponent->number())};
    }

    MaybeValue percent() {
        MaybeValue value = single();
        if (value && take_operator({"%"})) {
            return Value{value->number(), true};
        }
        return value;
    }

    MaybeValue single() {
        if (take("(")) {
            return until_closed();
        }
        if (take("sqrt")) {
            has_operation_ = true;
            const MaybeValue inside = take("(") ? until_closed() : signed_power();
            return inside ? MaybeValue(Value{std::sqrt(inside->number())}) : std::nullopt;
        }
        if (take("pi")) {
            return Value{std::numbers::pi};
        }
        skip_spaces();
        const auto number = take_number(rest_);
        return number ? MaybeValue(Value{*number}) : std::nullopt;
    }

    MaybeValue until_closed() {
        const MaybeValue inside = sum();
        return inside && take(")") ? MaybeValue(Value{inside->number()}) : std::nullopt;
    }

    std::string_view rest_;
    int depth_ = 0;
    bool has_operation_ = false;
};

}  // namespace

std::optional<double> calculate(std::string_view text) {
    const std::string lower = to_lower(text);
    return Parser(lower).parse();
}

std::optional<Result> calculator_answer(std::string_view query) {
    const std::string lower = to_lower(trim(query));
    std::string_view text = lower;
    const bool has_equals = text.ends_with('=');
    if (has_equals) {
        text.remove_suffix(1);
    }
    Parser parser(text);
    const auto value = parser.parse();
    if (!value || !parser.has_operation()) {
        return std::nullopt;
    }
    const std::string answer = format_number(*value);
    return Result{.title = has_equals ? answer : "= " + answer,
                  .detail = "",
                  .action = Result::Action::kCopy,
                  .value = without_commas(answer)};
}

}  // namespace mll
