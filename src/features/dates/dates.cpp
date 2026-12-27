#include "features/dates/dates.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <format>
#include <string>
#include <utility>
#include <variant>

#include "core/number.hpp"
#include "core/text.hpp"

namespace mll {
namespace {

using std::chrono::days;
using std::chrono::month;
using std::chrono::month_day;
using std::chrono::months;
using std::chrono::sys_days;
using std::chrono::weekday;
using std::chrono::year;
using std::chrono::year_month_day;
using std::chrono::years;

/// Longer text is not a question. This also keeps every key press fast.
constexpr std::size_t kLongestQuestion = 100;

/// "5000-10-10" is a sum, not a date.
constexpr int kFirstYear = 1600;
constexpr int kLastYear = 2999;

/// Answers stay within the years 1 to 9999.
constexpr int kMostYears = 9999;
constexpr int kMostDays = 366 * kMostYears;

/// The most years between two 29 Februaries.
constexpr int kLeapGap = 8;

constexpr std::array<std::string_view, 7> kWeekdays = {"sunday",   "monday", "tuesday", "wednesday",
                                                       "thursday", "friday", "saturday"};
constexpr std::array<std::string_view, 12> kMonths = {
    "january", "february", "march",     "april",   "may",      "june",
    "july",    "august",   "september", "october", "november", "december"};

/// A day as typed: exact, or one that comes back every year or every week.
using Day = std::variant<sys_days, month_day, weekday>;

struct TypedDay {
    Day day;
    bool clear_alone = true;  ///< Whether it is a question without anything around it.
};

enum class Unit { kDays, kWeeks, kMonths, kYears };

/// "1 year 2 months".
struct Span {
    int months = 0;
    int days = 0;
};

struct Answer {
    std::string text;
    std::string value;
};

/// The position of the name that starts with these letters: "dec", "sept", "friday".
std::optional<unsigned> find_name(auto& names, std::string_view letters) {
    constexpr std::size_t kShortest = 3;
    const auto found = std::ranges::find_if(
        names, [&](std::string_view name) { return name.starts_with(letters); });
    if (letters.size() < kShortest || found == names.end()) {
        return std::nullopt;
    }
    return static_cast<unsigned>(found - names.begin());
}

/// Only for a few digits.
int to_int(std::string_view digits) {
    int value = 0;
    for (const char c : digits) {
        value = value * 10 + (c - '0');
    }
    return value;
}

/// The exact day meant: the first one from `around` on, or the last one up to it.
std::optional<sys_days> settle(const Day& day, sys_days around, bool look_back = false) {
    if (const auto* exact = std::get_if<sys_days>(&day)) {
        return *exact;
    }
    if (const auto* name = std::get_if<weekday>(&day)) {
        const weekday now(around);
        return look_back ? around - (now - *name) : around + (*name - now);
    }
    const year this_year = year_month_day(around).year();
    for (int step = 0; step <= kLeapGap; ++step) {
        const auto date = std::get<month_day>(day) / (this_year + years(look_back ? -step : step));
        if (date.ok() && (look_back ? sys_days(date) <= around : sys_days(date) >= around)) {
            return date;
        }
    }
    return std::nullopt;
}

/// Months after 31 January end on the last day of a shorter month.
sys_days add_months(sys_days day, int count) {
    const year_month_day date = day;
    const auto target = date.year() / date.month() + months(count);
    const auto moved = target / date.day();
    return moved.ok() ? sys_days(moved) : sys_days(target / std::chrono::last);
}

std::optional<sys_days> shift(sys_days day, Span span, int direction) {
    if (span.months > 12 * kMostYears || span.days > kMostDays) {
        return std::nullopt;
    }
    const sys_days moved = add_months(day, direction * span.months) + days(direction * span.days);
    const int moved_year = static_cast<int>(year_month_day(moved).year());
    return moved_year >= 1 && moved_year <= kMostYears ? std::optional(moved) : std::nullopt;
}

/// Full months, and the share of the one that is not over yet.
double months_between(sys_days from, sys_days to) {
    if (to < from) {
        return -months_between(to, from);
    }
    const year_month_day first = from;
    const year_month_day last = to;
    auto full =
        static_cast<int>((last.year() / last.month() - first.year() / first.month()).count());
    if (add_months(from, full) > to) {
        --full;
    }
    const sys_days start = add_months(from, full);
    return full + static_cast<double>((to - start).count()) /
                      static_cast<double>((add_months(from, full + 1) - start).count());
}

Answer count_answer(sys_days from, sys_days to, Unit unit) {
    const auto day_count = static_cast<double>((to - from).count());
    double count = 0;
    std::string name;
    switch (unit) {
        case Unit::kDays:
            count = day_count;
            name = "day";
            break;
        case Unit::kWeeks:
            count = day_count / 7;
            name = "week";
            break;
        case Unit::kMonths:
            count = months_between(from, to);
            name = "month";
            break;
        case Unit::kYears:
            count = months_between(from, to) / 12;
            name = "year";
            break;
    }
    const std::string amount = format_number(std::round(count * 10) / 10);
    const bool one = amount == "1" || amount == "-1";
    return {amount + " " + name + (one ? "" : "s"), without_commas(amount)};
}

Answer day_answer(sys_days day) {
    const year_month_day date = day;
    std::string text = std::format("{:%A} {} {:%B} {}", day, static_cast<unsigned>(date.day()),
                                   date.month(), static_cast<int>(date.year()));
    return {text, text};
}

/// Reads a question from left to right.
class Reader {
  public:
    Reader(std::string_view text, sys_days today) : rest_(text), today_(today) {}

    std::optional<Answer> read() {
        if (take_word("in")) {  // "in 45 days"
            const auto span = take_span();
            return span ? moved_answer(today_, *span, 1) : std::nullopt;
        }
        if (const auto unit = take_unit()) {  // "days until 25 dec"
            return read_count(*unit);
        }
        const std::string_view start = rest_;
        if (const auto span = take_span()) {  // "45 days ago"
            return read_moved(*span);
        }
        rest_ = start;
        return read_day();  // "25 dec + 10 days"
    }

  private:
    void skip_spaces() { rest_ = trim(rest_); }

    std::string_view take_while(auto matches) {
        const auto end = std::ranges::find_if_not(rest_, matches);
        const auto taken = rest_.substr(0, static_cast<std::size_t>(end - rest_.begin()));
        rest_.remove_prefix(taken.size());
        return taken;
    }

    std::string_view take_letters() {
        skip_spaces();
        return take_while(is_letter);
    }

    bool take_word(std::string_view word) {
        const std::string_view start = rest_;
        if (take_letters() == word) {
            return true;
        }
        rest_ = start;
        return false;
    }

    bool take_sign(std::string_view sign) {
        skip_spaces();
        return take_prefix(rest_, sign);
    }

    std::optional<Unit> take_unit() {
        const std::string_view start = rest_;
        std::string_view word = take_letters();
        if (word.ends_with('s')) {
            word.remove_suffix(1);
        }
        constexpr std::array<std::string_view, 4> kNames = {"day", "week", "month", "year"};
        const auto found = std::ranges::find(kNames, word);
        if (found == kNames.end()) {
            rest_ = start;
            return std::nullopt;
        }
        return static_cast<Unit>(found - kNames.begin());
    }

    std::optional<Span> take_span() {
        Span span;
        bool any = false;
        while (true) {
            const std::string_view start = rest_;
            if (any) {
                take_word("and");
            }
            skip_spaces();
            const auto count = take_number(rest_);
            const auto unit = count ? take_unit() : std::nullopt;
            if (!unit) {
                rest_ = start;
                return any ? std::optional(span) : std::nullopt;
            }
            if (*count != std::floor(*count) || *count > kMostDays) {
                return std::nullopt;
            }
            const int whole = static_cast<int>(*count);
            switch (*unit) {
                case Unit::kDays:
                    span.days += whole;
                    break;
                case Unit::kWeeks:
                    span.days += 7 * whole;
                    break;
                case Unit::kMonths:
                    span.months += whole;
                    break;
                case Unit::kYears:
                    span.months += 12 * whole;
                    break;
            }
            any = true;
        }
    }

    /// "25/12/2026", "25.12.2026", "25-12-2026" or "2026-12-25".
    std::optional<sys_days> take_numeric_date() {
        const std::string_view start = rest_;
        const std::string_view first = take_while(is_digit);
        const char sign = rest_.empty() ? '\0' : rest_.front();
        const std::string_view sign_text = rest_.substr(0, 1);
        std::optional<sys_days> found;
        if (std::string_view("/.-").contains(sign) && take_prefix(rest_, sign_text)) {
            const std::string_view second = take_while(is_digit);
            const bool two_signs = take_prefix(rest_, sign_text);
            const std::string_view third = take_while(is_digit);
            if (two_signs && first.size() == 4 && sign == '-' && second.size() == 2 &&
                third.size() == 2) {
                found = exact_day(to_int(third), to_int(second), to_int(first));
            } else if (two_signs && is_short(first) && is_short(second) && third.size() == 4) {
                // The month comes first only where the day cannot.
                found = exact_day(to_int(first), to_int(second), to_int(third));
                if (!found) {
                    found = exact_day(to_int(second), to_int(first), to_int(third));
                }
            }
        }
        if (!found) {
            rest_ = start;
        }
        return found;
    }

    static bool is_short(std::string_view digits) {
        return digits.size() == 1 || digits.size() == 2;
    }

    static std::optional<sys_days> exact_day(int day_number, int month_number, int year_number) {
        const auto date =
            year(year_number) / month(static_cast<unsigned>(month_number)) / day_number;
        const bool likely = year_number >= kFirstYear && year_number <= kLastYear;
        return date.ok() && likely ? std::optional(sys_days(date)) : std::nullopt;
    }

    /// "25" or "25th".
    std::optional<std::chrono::day> take_day_number() {
        skip_spaces();
        const std::string_view digits = take_while(is_digit);
        if (!is_short(digits)) {
            return std::nullopt;
        }
        const std::string_view start = rest_;
        const std::string_view ending = take_while(is_letter);
        if (ending != "st" && ending != "nd" && ending != "rd" && ending != "th") {
            rest_ = start;
        }
        return std::chrono::day(static_cast<unsigned>(to_int(digits)));
    }

    std::optional<month> take_month() {
        const auto found = find_name(kMonths, take_letters());
        return found ? std::optional(month(*found + 1)) : std::nullopt;
    }

    std::optional<TypedDay> take_year(month_day date) {
        if (!date.ok()) {
            return std::nullopt;
        }
        const std::string_view start = rest_;
        take_sign(",");
        skip_spaces();
        const std::string_view digits = take_while(is_digit);
        if (digits.size() != 4) {
            rest_ = start;
            return TypedDay{date, false};
        }
        const auto exact =
            exact_day(static_cast<int>(static_cast<unsigned>(date.day())),
                      static_cast<int>(static_cast<unsigned>(date.month())), to_int(digits));
        return exact ? std::optional(TypedDay{*exact}) : std::nullopt;
    }

    std::optional<TypedDay> take_day() {
        skip_spaces();
        if (!rest_.empty() && is_digit(rest_.front())) {
            if (const auto date = take_numeric_date()) {
                return TypedDay{*date};
            }
            const auto number = take_day_number();
            take_word("of");
            const auto name = take_month();
            return number && name ? take_year(*name / *number) : std::nullopt;
        }

        const std::string_view word = take_letters();
        if (word == "today" || word == "now") {
            return TypedDay{today_, word == "today"};
        }
        if (word == "tomorrow") {
            return TypedDay{today_ + days(1)};
        }
        if (word == "yesterday") {
            return TypedDay{today_ - days(1)};
        }
        if (word == "next" || word == "last") {
            const bool next = word == "next";
            const auto name = find_name(kWeekdays, take_letters());
            const auto found =
                name ? settle(weekday(*name), today_ + days(next ? 1 : -1), !next) : std::nullopt;
            return found ? std::optional(TypedDay{*found}) : std::nullopt;
        }
        if (const auto name = find_name(kWeekdays, word)) {
            return TypedDay{weekday(*name), word == kWeekdays.at(*name)};
        }
        if (const auto name = find_name(kMonths, word)) {
            const auto number = take_day_number();
            return number ? take_year(month(*name + 1) / *number) : std::nullopt;
        }
        return std::nullopt;
    }

    [[nodiscard]] bool at_end() const { return trim(rest_).empty(); }

    std::optional<Answer> moved_answer(sys_days day, Span span, int direction) {
        const auto moved = shift(day, span, direction);
        return moved && at_end() ? std::optional(day_answer(*moved)) : std::nullopt;
    }

    /// A day without a year is the one closest to the other day.
    std::optional<Answer> between(const Day& from, const Day& to, Unit unit) {
        // "monday to friday" is not about two exact days.
        const bool both_repeat =
            std::holds_alternative<weekday>(from) && std::holds_alternative<weekday>(to);
        if (!at_end() || both_repeat) {
            return std::nullopt;
        }
        const auto* end = std::get_if<sys_days>(&to);
        const auto first = end != nullptr ? settle(from, *end, true) : settle(from, today_);
        const auto last = first ? settle(to, *first) : std::nullopt;
        return last ? std::optional(count_answer(*first, *last, unit)) : std::nullopt;
    }

    std::optional<Answer> read_count(Unit unit) {
        const bool since = take_word("since");
        if (!since && !take_word("until") && !take_word("till") && !take_word("to")) {
            return std::nullopt;
        }
        const auto day = take_day();
        if (!day) {
            return std::nullopt;
        }
        return since ? between(day->day, today_, unit) : between(today_, day->day, unit);
    }

    std::optional<Answer> read_moved(Span span) {
        if (take_word("ago")) {
            return moved_answer(today_, span, -1);
        }
        const bool before = take_word("before");
        if (!before && !take_word("from") && !take_word("after")) {
            return std::nullopt;
        }
        const auto day = take_day();
        const auto start = day ? settle(day->day, today_) : std::nullopt;
        return start ? moved_answer(*start, span, before ? -1 : 1) : std::nullopt;
    }

    std::optional<Answer> read_day() {
        const auto typed = take_day();
        if (!typed || (at_end() && !typed->clear_alone)) {
            return std::nullopt;
        }
        if (take_word("to") || take_word("until") || take_word("till")) {
            const auto end = take_day();
            return end ? between(typed->day, end->day, Unit::kDays) : std::nullopt;
        }
        Day day = typed->day;
        while (!at_end()) {
            const bool plus = take_sign("+");
            if (!plus && !take_sign("-") && !take_sign("−")) {
                return std::nullopt;
            }
            const std::string_view start = rest_;
            if (const auto span = take_span()) {
                const auto from = settle(day, today_);
                const auto moved = from ? shift(*from, *span, plus ? 1 : -1) : std::nullopt;
                if (!moved) {
                    return std::nullopt;
                }
                day = *moved;
                continue;
            }
            rest_ = start;
            const auto other = plus ? std::nullopt : take_day();  // "25 dec - today"
            return other ? between(other->day, day, Unit::kDays) : std::nullopt;
        }
        const auto found = settle(day, today_);
        return found ? std::optional(day_answer(*found)) : std::nullopt;
    }

    std::string_view rest_;
    sys_days today_;
};

}  // namespace

std::optional<Result> dates_answer(std::string_view query, year_month_day today) {
    if (query.size() > kLongestQuestion || !today.ok()) {
        return std::nullopt;
    }
    const std::string lower = to_lower(trim(query));
    std::string_view text = lower;
    const bool has_equals = text.ends_with('=');
    if (has_equals) {
        text.remove_suffix(1);
    }
    auto answer = Reader(text, today).read();
    if (!answer) {
        return std::nullopt;
    }
    return Result{.title = (has_equals ? "" : "= ") + answer->text,
                  .detail = "",
                  .action = Result::Action::kCopy,
                  .value = std::move(answer->value)};
}

}  // namespace mll
