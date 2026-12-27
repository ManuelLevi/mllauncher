#include "features/units/units.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <format>
#include <string>
#include <utility>
#include <vector>

#include "core/decimal.hpp"
#include "core/number.hpp"
#include "core/text.hpp"
#include "features/calculator/calculator.hpp"

namespace mll {
namespace {

/// Longer text is not a question. This also keeps every key press fast.
constexpr std::size_t kLongestQuestion = 100;

enum class Kind { kLength, kWeight, kTemperature, kVolume, kArea, kSpeed, kTime, kData };
using enum Kind;

struct Unit {
    std::string_view symbol;  ///< As shown.
    Kind kind;
    double size;             ///< In metres, kilograms, °C, litres, m², m/s, seconds or bytes.
    std::string_view names;  ///< As tidy() leaves them, without the plural "s".
    std::string_view counterpart = {};  ///< The symbol of the everyday one of the other system.
    double uk_size = 0;                 ///< Only for units that differ in the US and the UK.
    double zero = 0;                    ///< What it shows at 0 °C, for temperatures.
};

constexpr double kInch = 0.0254;
constexpr double kFoot = 0.3048;
constexpr double kYard = 0.9144;
constexpr double kMile = 1609.344;
constexpr double kPound = 0.45359237;
constexpr double kUsGallon = 3.785411784;
constexpr double kUkGallon = 4.54609;
constexpr double kHour = 3600;
constexpr double kDay = 24 * kHour;
constexpr double kYear = 365 * kDay;
constexpr double kKibi = 1024;

constexpr auto kUnits = std::to_array<Unit>({
    {"nm", kLength, 1e-9, "nm,nanometer"},
    {"µm", kLength, 1e-6, "µm,micrometer,micron"},
    {"mm", kLength, 0.001, "mm,millimeter", "in"},
    {"cm", kLength, 0.01, "cm,centimeter", "in"},
    {"m", kLength, 1, "m,meter", "ft"},
    {"km", kLength, 1000, "km,kilometer", "mi"},
    {"in", kLength, kInch, "in,inch,inches,\"", "cm"},
    {"ft", kLength, kFoot, "ft,foot,feet,'", "m"},
    {"yd", kLength, kYard, "yd,yard", "m"},
    {"mi", kLength, kMile, "mi,mile", "km"},
    {"nmi", kLength, 1852, "nmi,nautical mile", "km"},

    {"µg", kWeight, 1e-9, "µg,mcg,microgram"},
    {"mg", kWeight, 1e-6, "mg,milligram"},
    {"g", kWeight, 0.001, "g,gram", "oz"},
    {"kg", kWeight, 1, "kg,kilo,kilogram", "lb"},
    {"t", kWeight, 1000, "t,tonne,metric ton", "lb"},
    {"oz", kWeight, kPound / 16, "oz,ounce", "g"},
    {"lb", kWeight, kPound, "lb,pound", "kg"},
    {"stone", kWeight, 14 * kPound, "st,stone", "kg"},
    {"tons", kWeight, 2000 * kPound, "ton", "kg", 2240 * kPound},

    {"°C", kTemperature, 1, "c,°c,celsius,°celsius,centigrade,°centigrade", "°F"},
    {"°F", kTemperature, 5.0 / 9, "f,°f,fahrenheit,°fahrenheit", "°C", 0, 32},
    {"K", kTemperature, 1, "k,kelvin", "", 0, 273.15},

    {"ml", kVolume, 0.001, "ml,milliliter", "fl oz"},
    {"cl", kVolume, 0.01, "cl,centiliter", "fl oz"},
    {"dl", kVolume, 0.1, "dl,deciliter", "fl oz"},
    {"L", kVolume, 1, "l,liter", "gal"},
    {"cm³", kVolume, 0.001, "cm3,cc,cu cm,cu centimeter", "in³"},
    {"m³", kVolume, 1000, "m3,cu m,cu meter", "ft³"},
    {"in³", kVolume, 1000 * kInch * kInch * kInch, "in3,cu in,cu inch,cu inches", "cm³"},
    {"ft³", kVolume, 1000 * kFoot * kFoot * kFoot, "ft3,cu ft,cu foot,cu feet", "m³"},
    {"yd³", kVolume, 1000 * kYard * kYard * kYard, "yd3,cu yd,cu yard", "m³"},
    {"gal", kVolume, kUsGallon, "gal,gallon", "L", kUkGallon},
    {"qt", kVolume, kUsGallon / 4, "qt,quart", "L", kUkGallon / 4},
    {"pt", kVolume, kUsGallon / 8, "pt,pint", "ml", kUkGallon / 8},
    {"fl oz", kVolume, kUsGallon / 128, "fl oz,floz,fluid ounce", "ml", kUkGallon / 160},
    {"US cups", kVolume, kUsGallon / 16, "cup,us cup", "ml"},
    {"US tbsp", kVolume, kUsGallon / 256, "tbsp,tablespoon,us tbsp,us tablespoon", "ml"},
    {"US tsp", kVolume, kUsGallon / 768, "tsp,teaspoon,us tsp,us teaspoon", "ml"},

    {"mm²", kArea, 1e-6, "mm2,sq mm,sq millimeter", "in²"},
    {"cm²", kArea, 1e-4, "cm2,sq cm,sq centimeter", "in²"},
    {"m²", kArea, 1, "m2,sqm,sq m,sq meter", "ft²"},
    {"km²", kArea, 1e6, "km2,sq km,sq kilometer", "mi²"},
    {"ha", kArea, 1e4, "ha,hectare", "acres"},
    {"in²", kArea, kInch* kInch, "in2,sq in,sq inch,sq inches", "cm²"},
    {"ft²", kArea, kFoot* kFoot, "ft2,sqft,sq ft,sq foot,sq feet", "m²"},
    {"yd²", kArea, kYard* kYard, "yd2,sq yd,sq yard", "m²"},
    {"mi²", kArea, kMile* kMile, "mi2,sq mi,sq mile", "km²"},
    {"acres", kArea, 4840 * kYard* kYard, "acre", "ha"},

    {"m/s", kSpeed, 1, "m/s,m/sec,meter/second,meters/second", "mph"},
    {"km/h", kSpeed, 1000 / kHour, "km/h,kmh,kph,km/hr,km/hour,kilometer/hour,kilometers/hour",
     "mph"},
    {"ft/s", kSpeed, kFoot, "ft/s,fps,ft/sec,foot/second,feet/second", "m/s"},
    {"mph", kSpeed, kMile / kHour, "mph,mi/h,mile/hour,miles/hour", "km/h"},
    {"knots", kSpeed, 1852 / kHour, "kn,kt,knot", "km/h"},

    {"ns", kTime, 1e-9, "ns,nanosecond"},
    {"µs", kTime, 1e-6, "µs,microsecond"},
    {"ms", kTime, 0.001, "ms,millisecond"},
    {"s", kTime, 1, "s,sec,second"},
    {"min", kTime, 60, "min,minute"},
    {"h", kTime, kHour, "h,hr,hour"},
    {"days", kTime, kDay, "d,day"},
    {"weeks", kTime, 7 * kDay, "wk,week"},
    {"months", kTime, kYear / 12, "month"},
    {"years", kTime, kYear, "yr,year"},

    {"bytes", kData, 1, "b,byte"},
    {"kB", kData, 1e3, "kb,kilobyte"},
    {"MB", kData, 1e6, "mb,megabyte"},
    {"GB", kData, 1e9, "gb,gigabyte"},
    {"TB", kData, 1e12, "tb,terabyte"},
    {"PB", kData, 1e15, "pb,petabyte"},
    {"KiB", kData, kKibi, "kib,kibibyte"},
    {"MiB", kData, kKibi* kKibi, "mib,mebibyte"},
    {"GiB", kData, kKibi * kKibi * kKibi, "gib,gibibyte"},
    {"TiB", kData, kKibi * kKibi * kKibi* kKibi, "tib,tebibyte"},
    {"PiB", kData, kKibi * kKibi * kKibi * kKibi * kKibi, "pib,pebibyte"},
    {"bits", kData, 1.0 / 8, "bit"},
    {"kbit", kData, 1e3 / 8, "kbit,kilobit"},
    {"Mbit", kData, 1e6 / 8, "mbit,megabit"},
    {"Gbit", kData, 1e9 / 8, "gbit,gigabit"},
    {"Tbit", kData, 1e12 / 8, "tbit,terabit"},
    {"Kibit", kData, kKibi / 8, "kibit,kibibit"},
    {"Mibit", kData, kKibi* kKibi / 8, "mibit,mebibit"},
    {"Gibit", kData, kKibi * kKibi * kKibi / 8, "gibit,gibibit"},
    {"Tibit", kData, kKibi * kKibi * kKibi* kKibi / 8, "tibit,tebibit"},
});

constexpr const Unit* find_symbol(std::string_view symbol) {
    const auto* unit = std::ranges::find(kUnits, symbol, &Unit::symbol);
    return unit == kUnits.end() ? nullptr : unit;
}
static_assert(std::ranges::all_of(kUnits, [](const Unit& unit) {
    return unit.counterpart.empty() || find_symbol(unit.counterpart) != nullptr;
}));

/// Applied in this order, so that each name needs to be known in one spelling only.
constexpr auto kSpellings = std::to_array<std::pair<std::string_view, std::string_view>>({
    {"metre", "meter"},
    {"litre", "liter"},
    {"square ", "sq "},
    {"cubic ", "cu "},
    {" ^", "^"},
    {"^2", "2"},
    {"^3", "3"},
    {"²", "2"},
    {"³", "3"},
    {" per ", "/"},
    {"μ", "µ"},  // The Greek letter and the sign look the same.
    {"º", "°"},
    {"degrees ", "°"},
    {"degree ", "°"},
    {"deg ", "°"},
    {"° ", "°"},
});

constexpr std::array<std::string_view, 4> kLinkWords = {"to ", "in ", "into ", "as "};

/// These mean money, points and "1st" as often as they mean a measure.
constexpr std::array<std::string_view, 3> kUnclearAlone = {"pound", "pt", "st"};

/// "Mb" is megabits and "MB" megabytes. In small letters, "mb" means megabytes too.
std::string spell_out_bits(std::string_view typed) {
    std::string text;
    for (std::size_t i = 0; i < typed.size(); ++i) {
        text.push_back(typed[i]);
        const bool last = i + 1 == typed.size() || !is_letter(typed[i + 1]);
        const std::size_t back = i > 0 && typed[i - 1] == 'i' ? 2 : 1;
        if (typed[i] == 'b' && last && i >= back &&
            std::string_view("KMGTP").contains(typed[i - back])) {
            text.append("it");
        }
    }
    return text;
}

std::string tidy(std::string_view typed) {
    std::string text = to_lower(spell_out_bits(typed));
    for (const auto& [from, to] : kSpellings) {
        for (auto at = text.find(from); at != std::string::npos;
             at = text.find(from, at + to.size())) {
            text.replace(at, from.size(), to);
        }
    }
    return text;
}

enum class Side { kUnsaid, kUs, kUk };

struct TypedUnit {
    const Unit* unit = nullptr;
    std::string_view name;  ///< The one of its names that was typed.
    Side side = Side::kUnsaid;
};

struct Part {
    double amount = 0;
    TypedUnit typed;
};

struct Question {
    std::vector<Part> parts;  ///< Two for "5 ft 11 in".
    TypedUnit target;
};

/// True if a name of this length at the start of `text` is not part of a longer one.
bool ends_at(std::string_view text, std::size_t length) {
    return length == text.size() ||
           (!is_letter(text[length]) && !(is_digit(text[length - 1]) && is_digit(text[length])));
}

/// How much of the start of `text` is this name or its plural. 0 if it is something else.
std::size_t match_name(std::string_view text, std::string_view name) {
    if (!text.starts_with(name)) {
        return 0;
    }
    const std::size_t length = name.size();
    if (ends_at(text, length)) {
        return length;
    }
    const bool plural = length > 1 && text[length] == 's' && ends_at(text, length + 1);
    return plural ? length + 1 : 0;
}

/// Takes the longest name that fits, so that "m/s" is not read as "m".
std::optional<TypedUnit> take_unit(std::string_view& text) {
    TypedUnit best;
    std::size_t best_length = 0;
    const auto look = [&](std::string_view rest, std::size_t skipped, Side side) {
        for (const Unit& unit : kUnits) {
            if (side != Side::kUnsaid && unit.uk_size == 0) {
                continue;
            }
            for (std::string_view names = unit.names; !names.empty();) {
                const std::string_view name = names.substr(0, names.find(','));
                names.remove_prefix(std::min(name.size() + 1, names.size()));
                const std::size_t length = match_name(rest, name);
                if (length > 0 && length + skipped > best_length) {
                    best = {&unit, name, side};
                    best_length = length + skipped;
                }
            }
        }
    };
    look(text, 0, Side::kUnsaid);
    for (const auto& [word, side] : {std::pair<std::string_view, Side>{"us ", Side::kUs},
                                     {"uk ", Side::kUk},
                                     {"imperial ", Side::kUk}}) {
        if (text.starts_with(word)) {
            look(text.substr(word.size()), word.size(), side);
        }
    }
    if (best_length == 0) {
        return std::nullopt;
    }
    text = trim(text.substr(best_length));
    return best;
}

/// Reads the "11 in" that follows "5 ft". The unit may be left out after feet.
std::optional<Part> take_smaller_part(std::string_view& text, const Unit& before) {
    const auto amount = take_number(text);
    if (!amount || before.kind == kTemperature) {
        return std::nullopt;
    }
    text = trim(text);
    if (const auto typed = take_unit(text)) {
        const bool fits = typed->unit->kind == before.kind && typed->unit->size < before.size;
        return fits ? std::optional(Part{*amount, *typed}) : std::nullopt;
    }
    if (before.symbol != "ft" || *amount >= kFoot / kInch) {
        return std::nullopt;
    }
    return Part{*amount, {find_symbol("in"), "in"}};
}

/// "5m" is five million and "5g" a phone network. "5 m" and "500g" are measures.
bool is_clear_alone(std::string_view amount, std::string_view name) {
    if (std::ranges::contains(kUnclearAlone, name)) {
        return false;
    }
    const bool stuck_letter = !amount.ends_with(' ') && name.size() == 1 && is_letter(name.front());
    return !stuck_letter || (name != "m" && amount.size() > 1);
}

std::optional<Question> read_question(std::string_view typed) {
    const auto amount_end =
        std::min(typed.find_first_not_of("0123456789.,+-−*×xX/÷^() "), typed.size());
    const std::string_view amount_text = typed.substr(0, amount_end);
    const auto amount = calculate(amount_text);
    if (!amount || amount_end == typed.size()) {
        return std::nullopt;
    }
    const std::string tidied = tidy(typed.substr(amount_end));
    std::string_view text = tidied;
    const auto first = take_unit(text);
    if (!first) {
        return std::nullopt;
    }
    Question question{.parts = {{*amount, *first}}, .target = {}};
    while (!text.empty() && is_digit(text.front())) {
        const auto part = take_smaller_part(text, *question.parts.back().typed.unit);
        if (!part) {
            return std::nullopt;
        }
        question.parts.push_back(*part);
    }
    if (text.empty()) {
        const bool clear = question.parts.size() > 1 || is_clear_alone(amount_text, first->name);
        question.target.unit = find_symbol(first->unit->counterpart);
        return clear && question.target.unit != nullptr ? std::optional(question) : std::nullopt;
    }
    for (const std::string_view link : kLinkWords) {
        if (take_prefix(text, link)) {
            text = trim(text);
            break;
        }
    }
    const auto target = take_unit(text);
    if (!target || !text.empty() || target->unit->kind != first->unit->kind) {
        return std::nullopt;
    }
    question.target = *target;
    return question;
}

double round_to(double value, int digits) {
    const std::string text = std::format("{:.{}e}", value, digits - 1);
    std::string_view rest = text;
    return take_decimal(rest).value_or(value);
}

/// Exact if that takes few digits, or else as precise as a person needs.
double round_for_people(double value) {
    constexpr int kExactDigits = 10;
    constexpr int kEnoughDigits = 6;
    constexpr double kNoise = 1e-14;  // What the computer itself adds by rounding.
    const double size = std::abs(value);
    for (const double tidy_value : {std::round(value), round_to(value, kExactDigits)}) {
        if (std::abs(value - tidy_value) <= size * kNoise) {
            return tidy_value;
        }
    }
    // Digits before the point are never rounded away.
    return size >= std::pow(10, kEnoughDigits) ? std::round(value) : round_to(value, kEnoughDigits);
}

struct Answer {
    std::string amount;
    std::string symbol;
};

std::optional<Answer> convert(const Question& question) {
    const std::vector<Part>& parts = question.parts;
    const TypedUnit& target = question.target;

    // "1 uk gallon in pints" means UK pints. The US ones count when nothing is said.
    Side side = target.side;
    for (const Part& part : parts) {
        side = side == Side::kUnsaid ? part.typed.side : side;
    }
    const auto is_uk = [&](const TypedUnit& typed) {
        return typed.unit->uk_size > 0 &&
               (typed.side == Side::kUnsaid ? side : typed.side) == Side::kUk;
    };
    const auto size = [&](const TypedUnit& typed) {
        return is_uk(typed) ? typed.unit->uk_size : typed.unit->size;
    };
    if (parts.size() == 1 && parts.front().typed.unit == target.unit &&
        size(parts.front().typed) == size(target)) {
        return std::nullopt;
    }

    double total = 0;
    bool guessed_us = false;
    for (const Part& part : parts) {
        const double step = (part.amount - part.typed.unit->zero) * size(part.typed);
        // "-5 ft 6 in" is five and a half feet below zero.
        total += parts.front().amount < 0 && &part != &parts.front() ? -step : step;
        guessed_us = guessed_us || (side == Side::kUnsaid && part.typed.unit->uk_size > 0);
    }
    const double converted = round_for_people(total / size(target) + target.unit->zero);
    if (!std::isfinite(converted)) {
        return std::nullopt;
    }

    Answer answer{format_number(converted), std::string(target.unit->symbol)};
    // Short symbols such as "ms" are not plurals.
    if (answer.amount == "1" && answer.symbol.size() > 3 && answer.symbol.ends_with('s')) {
        answer.symbol.pop_back();
    }
    if (target.unit->uk_size > 0) {
        answer.symbol.insert(0, is_uk(target) ? "UK " : "US ");
    } else if (guessed_us) {
        answer.symbol.append(" (US)");
    }
    return answer;
}

}  // namespace

std::optional<Result> units_answer(std::string_view query) {
    if (query.size() > kLongestQuestion) {
        return std::nullopt;
    }
    std::string_view text = trim(query);
    const bool has_equals = text.ends_with('=');
    if (has_equals) {
        text = trim(text.substr(0, text.size() - 1));
    }
    const auto question = read_question(text);
    const auto answer = question ? convert(*question) : std::nullopt;
    if (!answer) {
        return std::nullopt;
    }
    return Result{.title = (has_equals ? "" : "= ") + answer->amount + " " + answer->symbol,
                  .detail = "",
                  .action = Result::Action::kCopy,
                  .value = without_commas(answer->amount)};
}

}  // namespace mll
