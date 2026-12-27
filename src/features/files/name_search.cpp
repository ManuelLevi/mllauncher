#include "features/files/name_search.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cstring>
#include <utility>

#include "core/fold.hpp"
#include "core/text.hpp"
#include "core/utf8.hpp"

namespace mll {
namespace {

constexpr std::size_t kSearchJobs = 4;
constexpr std::size_t kWord = sizeof(std::uint64_t);

bool is_accented(char c) { return static_cast<unsigned char>(c) >= 0x80; }
bool is_plain(std::string_view name) { return std::ranges::none_of(name, is_accented); }

bool is_lower(char c) { return c >= 'a' && c <= 'z'; }
bool is_upper(char c) { return c >= 'A' && c <= 'Z'; }
char lower(char c) { return is_upper(c) ? static_cast<char>(c + 32) : c; }

bool is_word_start(std::string_view name, std::size_t at) {
    return at == 0 || !is_in_word(name[at - 1]) || (is_lower(name[at - 1]) && is_upper(name[at]));
}

/// The name without accents. A capital shows where a word starts inside a word.
std::string without_accents(std::string_view name) {
    Folded folded = fold(name);
    std::string& text = folded.text;
    for (const std::size_t start : folded.word_starts) {
        if (start > 0 && text[start - 1] != ' ' && is_lower(text[start])) {
            text[start] = static_cast<char>(text[start] - 32);
        }
    }
    return std::move(text);
}

/// Where the name that `place` is in starts.
std::size_t name_start(std::string_view names, std::size_t place) {
    while (place > 0 && names[place - 1] != '\0') {
        --place;
    }
    return place;
}

/// How well a name matches, best first. Examples are for "Holiday photos.zip".
enum class Match : std::uint32_t {
    kExact,       ///< holiday photos zip
    kPrefix,      ///< holi
    kWordStarts,  ///< photos hol
    kInside,      ///< otos
    kNone,
};

bool has_word_at(std::string_view name, std::size_t at, std::string_view word) {
    if (name.size() - at < word.size()) {
        return false;
    }
    const std::string_view part = name.substr(at, word.size());
    return std::ranges::equal(part, word, {}, lower);
}

/// Whether the name is the query or starts with it, or neither.
Match match_start(std::string_view name, std::string_view query) {
    std::size_t matched = 0;
    bool after_gap = false;
    for (const char c : name) {
        if (!is_in_word(c)) {
            after_gap = matched > 0;
            continue;
        }
        if (matched == query.size()) {
            return Match::kPrefix;
        }
        if (after_gap) {
            after_gap = false;
            if (query[matched] != ' ') {
                return Match::kNone;
            }
            ++matched;
        }
        if (matched == query.size() || lower(c) != query[matched]) {
            return Match::kNone;
        }
        ++matched;
    }
    return matched == query.size() ? Match::kExact : Match::kNone;
}

Match match_word(std::string_view name, std::string_view word) {
    Match best = Match::kNone;
    for (std::size_t at = 0; at + word.size() <= name.size(); ++at) {
        if (lower(name[at]) == word.front() && has_word_at(name, at, word)) {
            if (is_word_start(name, at)) {
                return Match::kWordStarts;
            }
            best = Match::kInside;
        }
    }
    return best;
}

Match match_words(std::string_view name, const std::vector<std::string>& words) {
    Match worst = Match::kWordStarts;
    for (const std::string_view word : words) {
        worst = std::max(worst, match_word(name, word));
        if (worst == Match::kNone) {
            break;
        }
    }
    return worst;
}

/// Lower is better: first how well it matches, then how short the name is.
std::uint32_t make_rank(Match match, std::size_t length) {
    constexpr std::size_t kMaxLength = 0xFFFF;
    return static_cast<std::uint32_t>(match) << 16U |
           static_cast<std::uint32_t>(std::min(length, kMaxLength));
}

/// Calls `on_place` with places where `word` may be, in order; it returns where
/// to go on. Reads 64 letters at a time in a way that the compiler turns into
/// vector instructions.
template <typename OnPlace>
void find_places(std::string_view text, std::string_view word, OnPlace on_place) {
    constexpr std::size_t kBlock = 64;
    constexpr unsigned kLowerCase = 0x20;  // Letters become small ones, digits stay the same.
    const auto simplify = [](char c) {
        return static_cast<unsigned char>(static_cast<unsigned char>(c) | kLowerCase);
    };
    const unsigned char first = simplify(word.front());
    const unsigned char last = simplify(word.back());
    const std::size_t distance = word.size() - 1;

    std::size_t next = 0;
    std::size_t at = 0;
    for (; at + kBlock + distance <= text.size(); at += kBlock) {
        const char* const block = text.data() + at;
        std::array<unsigned char, kBlock> marks;
        unsigned char any = 0;
        for (std::size_t i = 0; i < kBlock; ++i) {
            const int other = (simplify(block[i]) ^ first) | (simplify(block[i + distance]) ^ last);
            marks.data()[i] = other == 0;
            any |= marks.data()[i];
        }
        if (any == 0) {
            continue;
        }
        // One bit for each letter of the block.
        std::uint64_t places = 0;
        for (std::size_t part = 0; part < kBlock; part += kWord) {
            constexpr std::uint64_t kGather = 0x0102'0408'1020'4080;
            std::uint64_t bytes = 0;
            std::memcpy(&bytes, marks.data() + part, kWord);
            places |= (bytes * kGather >> 56U) << part;
        }
        for (; places != 0; places &= places - 1) {
            const std::size_t place = at + static_cast<std::size_t>(std::countr_zero(places));
            if (place >= next) {
                next = on_place(place);
            }
        }
    }
    for (at = std::max(at, next); at + word.size() <= text.size(); at = std::max(at + 1, next)) {
        next = on_place(at);
    }
}

/// How well a name matches a query of only one word, going by one place in it.
Match match_place(std::string_view text, std::size_t place, std::string_view word) {
    if (!is_word_start(text, place)) {
        return Match::kInside;
    }
    for (std::size_t i = place; i > 0 && text[i - 1] != '\0'; --i) {
        if (is_in_word(text[i - 1])) {
            return Match::kWordStarts;
        }
    }
    for (std::size_t i = place + word.size(); i < text.size() && text[i] != '\0'; ++i) {
        if (is_in_word(text[i])) {
            return Match::kPrefix;
        }
    }
    return Match::kExact;
}

}  // namespace

void append_name(std::pmr::string& names, std::string_view name) {
    names.append(name).push_back('\0');
    if (!is_plain(name)) {
        names.append(1, '/').append(without_accents(name)).push_back('\0');
    }
}

std::string_view name_at(std::string_view names, std::size_t start) {
    const std::string_view rest = names.substr(std::min(start, names.size()));
    return rest.substr(0, rest.find('\0'));
}

std::optional<NameQuery> read_name_query(std::string_view typed) {
    constexpr std::ptrdiff_t kMinLetters = 2;
    NameQuery query{.text = fold(typed).text, .words = {}};
    const auto letters = std::ranges::count_if(
        query.text, [](char c) { return c != ' ' && !is_inside_character(c); });
    if (letters < kMinLetters) {
        return std::nullopt;
    }
    for (const std::string_view word : split_words(query.text)) {
        query.words.emplace_back(word);
    }
    std::ranges::stable_sort(query.words, std::greater(), &std::string::size);
    return query;
}

void search_names(std::string_view text, std::size_t source, const NameQuery& query,
                  BestNameHits& best, const IsCurrentName& is_current) {
    const std::string_view word = query.words.front();
    const bool only_word = query.words.size() == 1;
    find_places(text, word, [&](std::size_t place) {
        if (!has_word_at(text, place, word)) {
            return place + 1;
        }
        // Once there are enough good hits, nearly every place ends at one of the
        // next checks. A better place in the same name gets its own turn.
        Match possible = only_word                    ? match_place(text, place, word)
                         : is_word_start(text, place) ? Match::kExact
                                                      : Match::kInside;
        if (!best.has_room_for(make_rank(possible, word.size()))) {
            return place + 1;
        }
        const std::size_t end = std::min(text.find('\0', place), text.size());
        if (!best.has_room_for(make_rank(possible, end - place))) {
            return place + 1;
        }

        std::size_t start = name_start(text, place);
        std::string_view name = text.substr(start, end - start);
        if (name.front() == '/') {  // The name before it, without accents.
            name.remove_prefix(1);
            start = name_start(text, start - 1);
        } else if (!is_plain(name)) {
            return end + 1;
        }
        const Match beginning = match_start(name, query.text);
        possible = beginning != Match::kNone ? beginning : std::max(possible, Match::kWordStarts);
        if (!best.has_room_for(make_rank(possible, name.size()))) {
            return place + 1;
        }
        const Match found = beginning != Match::kNone ? beginning : match_words(name, query.words);
        const std::uint32_t rank = make_rank(found, name.size());
        if (found != Match::kNone && best.has_room_for(rank) &&
            (!is_current || is_current(start))) {
            best.add({rank, static_cast<std::uint32_t>(source), static_cast<std::uint32_t>(start)});
        }
        return end + 1;
    });
}

std::vector<NameHit> search_long_names(std::string_view text, const NameQuery& query,
                                       std::size_t limit, const RunJobs& run_jobs,
                                       const IsCurrentName& is_current) {
    // Every part starts with a name, never with its form without accents.
    const auto part_start = [&](std::size_t part) {
        std::size_t start = text.size() / kSearchJobs * part;
        while (start > 0 && start < text.size() &&
               (text[start - 1] != '\0' || text[start] == '/')) {
            ++start;
        }
        return part == kSearchJobs ? text.size() : start;
    };
    std::vector<BestNameHits> best(kSearchJobs, BestNameHits(limit));
    run_jobs(kSearchJobs, [&](std::size_t job) {
        const std::size_t start = part_start(job);
        search_names(text.substr(start, part_start(job + 1) - start), start, query, best[job],
                     [&](std::size_t position) { return is_current(start + position); });
    });
    std::vector<NameHit> hits;
    for (const BestNameHits& part : best) {
        for (const NameHit& hit : part.hits()) {
            hits.push_back({hit.rank, 0, hit.source + hit.position});
        }
    }
    std::ranges::stable_sort(hits, {}, &NameHit::rank);
    hits.resize(std::min(hits.size(), limit));
    return hits;
}

}  // namespace mll
