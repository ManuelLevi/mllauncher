#include "features/clipboard/clip_text.hpp"

#include <cstddef>
#include <format>
#include <ranges>
#include <unordered_set>

#include "core/fold.hpp"
#include "core/text.hpp"
#include "core/utf8.hpp"

namespace mll {
namespace {

using std::chrono::days;
using std::chrono::floor;
using std::chrono::minutes;
using std::chrono::sys_seconds;

/// About what fits in a row of the menu, in characters.
constexpr std::size_t kTitleLength = 100;
/// A match after this many bytes would not be seen in the title.
constexpr std::size_t kFarIntoText = 50;
/// How much of the text before a far match is shown, in bytes.
constexpr std::size_t kBeforeMatch = 24;
constexpr std::string_view kEllipsis = "…";

/// The same as text.find(word), but many times faster in long texts.
std::size_t find_word(std::string_view text, std::string_view word) {
    constexpr std::size_t kBlock = 64;
    const std::size_t middle = word.size() / 2;
    const std::size_t last = word.size() - 1;
    std::size_t start = 0;
    // Looks at a whole block at once: do three letters of the word fit anywhere in it?
    for (; start + kBlock + last <= text.size(); start += kBlock) {
        const std::string_view block = text.substr(start, kBlock + last);
        const char* place = block.data();
        unsigned fits = 0;
        for (std::size_t i = 0; i < kBlock; ++i) {
            fits |= static_cast<unsigned>(place[i] == word.front()) &
                    static_cast<unsigned>(place[i + middle] == word[middle]) &
                    static_cast<unsigned>(place[i + last] == word.back());
        }
        const std::size_t found = fits != 0 ? block.find(word) : std::string_view::npos;
        if (found != std::string_view::npos) {
            return start + found;
        }
    }
    return text.find(word, start);
}

bool is_gap(char c) { return static_cast<unsigned char>(c) <= ' ' || c == '\x7F'; }

/// The start of `text` in one line, with every gap as one space.
std::string first_line(std::string_view text) {
    std::string line;
    std::size_t length = 0;
    bool gap = false;
    for (const char c : text) {
        if (is_gap(c)) {
            gap = !line.empty();
            continue;
        }
        if (!is_inside_character(c)) {
            if (length >= kTitleLength) {
                return line.append(kEllipsis);
            }
            ++length;
        }
        if (gap) {
            line.push_back(' ');
            ++length;
            gap = false;
        }
        line.push_back(c);
    }
    return line;
}

/// Where the folded `word` is in `text`, in bytes. 0 if that is hard to say.
std::size_t position_of(std::string_view word, std::string_view text) {
    if (const std::size_t found = find_word(to_lower(text), word); found != std::string::npos) {
        return found;
    }
    // It has accents. Folding is slow and moves the letters, so go block by block, and not on and
    // on in a very long text.
    constexpr std::size_t kBlock = 1024;
    constexpr std::size_t kSlowSearch = 1 << 16;
    for (std::size_t start = 0; start < std::min(text.size(), kSlowSearch);) {
        std::string_view block = text.substr(start, kBlock);
        const std::size_t cut = block.find_last_of(" \n");
        if (block.size() == kBlock && cut != std::string_view::npos && cut > 0) {
            block = block.substr(0, cut);
        }
        const std::size_t found = fold(block).text.find(word);
        if (found != std::string::npos) {
            const auto is_before_match = [&](std::size_t place) {
                do {
                    ++place;  // To the end of the character.
                } while (place < block.size() && is_inside_character(block[place]));
                return fold(block.substr(0, place)).text.size() <= found;
            };
            const auto places = std::views::iota(std::size_t{0}, block.size());
            return start + *std::ranges::partition_point(places, is_before_match);
        }
        start += block.size();
    }
    return 0;
}

}  // namespace

bool has_word(std::string_view text, std::string_view word) {
    return find_word(text, word) != std::string_view::npos;
}

std::string different_words(std::string_view text) {
    // Piece by piece, because folding needs several times the memory of the text.
    constexpr std::size_t kPiece = 1 << 14;
    std::unordered_set<std::string> seen;
    std::string words;
    while (!text.empty()) {
        const std::string_view piece = text.substr(0, text.find_first_of(" \n", kPiece));
        const std::string folded = fold(piece).text;
        for (const std::string_view word : split_words(folded)) {
            if (seen.emplace(word).second) {
                words.append(word).push_back(' ');
            }
        }
        text.remove_prefix(piece.size());
    }
    return words;
}

std::string without_case(std::string_view text) {
    std::string plain;
    plain.reserve(text.size());
    while (!text.empty()) {
        const auto end = std::ranges::find_if_not(text, is_in_word);
        const auto length = static_cast<std::size_t>(end - text.begin());
        if (length > 0) {
            plain.append(fold(text.substr(0, length)).text);
            text.remove_prefix(length);
            continue;
        }
        if (!is_gap(text.front())) {
            plain.push_back(text.front());
        } else if (!plain.ends_with(' ')) {
            plain.push_back(' ');
        }
        text.remove_prefix(1);
    }
    return plain;
}

std::string make_title(std::string_view text, std::string_view word) {
    const std::size_t match = word.empty() ? 0 : position_of(word, text);
    if (match < kFarIntoText) {
        return first_line(text);
    }
    const std::size_t start = std::min(text.find_first_of(" \n\t", match - kBeforeMatch), match);
    return std::string(kEllipsis).append(first_line(text.substr(start)));
}

std::string describe_time(sys_seconds time, sys_seconds now, const std::string& zone,
                          const ZoneDatabase& zones) {
    const auto age = floor<minutes>(now - time);
    if (age < minutes(1)) {
        return "just now";
    }
    if (age < std::chrono::hours(1)) {
        return std::format("{} min ago", age.count());
    }
    const auto here = [&](sys_seconds moment) {
        return moment + zones.offset(zone, moment).value_or(std::chrono::seconds(0));
    };
    const sys_seconds clock = here(time);
    const auto days_ago = floor<days>(here(now)) - floor<days>(clock);
    if (days_ago > days(1)) {
        return short_date(floor<days>(clock));
    }
    return std::format("{} {:%H:%M}", days_ago == days(0) ? "today" : "yesterday",
                       floor<minutes>(clock));
}

}  // namespace mll
