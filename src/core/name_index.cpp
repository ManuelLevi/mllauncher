#include "core/name_index.hpp"

#include <algorithm>
#include <ranges>
#include <string>
#include <tuple>
#include <utility>

#include "core/text.hpp"

namespace mll {
namespace {

/// How well a name matches, best first. Examples are for "Visual Studio Code".
enum class Match {
    kExact,      ///< visual studio code
    kPrefix,     ///< vis
    kWordStart,  ///< code
    kInitials,   ///< vsc
    kAllWords,   ///< code vis
    kInside,     ///< tudio
    kScattered,  ///< vscode
    kNone,
};

/// Shorter queries would match nearly every name.
constexpr std::size_t kMinScattered = 3;

struct SearchText {
    std::string text;
    std::string joined;  ///< Without spaces.
    std::vector<std::string_view> words;
};

bool starts_a_word(const Folded& name, std::string_view part) {
    const std::string_view text = name.text;
    return std::ranges::any_of(
        name.word_starts, [&](std::size_t start) { return text.substr(start).starts_with(part); });
}

bool matches_initials(const Folded& name, std::string_view letters) {
    return letters.size() >= 2 && letters.size() <= name.word_starts.size() &&
           std::ranges::equal(letters, name.word_starts | std::views::take(letters.size()), {}, {},
                              [&](std::size_t start) { return name.text[start]; });
}

/// The letters appear in order, the first one at the start of a word.
bool matches_scattered(const Folded& name, std::string_view letters) {
    if (letters.size() < kMinScattered) {
        return false;
    }
    return std::ranges::any_of(name.word_starts, [&](std::size_t start) {
        if (name.text[start] != letters.front()) {
            return false;
        }
        std::size_t matched = 0;
        for (const char c : std::string_view(name.text).substr(start)) {
            if (matched < letters.size() && c == letters[matched]) {
                ++matched;
            }
        }
        return matched == letters.size();
    });
}

Match match(const Folded& name, const SearchText& query) {
    if (name.text == query.text) {
        return Match::kExact;
    }
    if (name.text.starts_with(query.text)) {
        return Match::kPrefix;
    }
    if (starts_a_word(name, query.text)) {
        return Match::kWordStart;
    }
    if (matches_initials(name, query.joined)) {
        return Match::kInitials;
    }
    if (std::ranges::all_of(query.words, [&](auto word) { return starts_a_word(name, word); })) {
        return Match::kAllWords;
    }
    if (name.text.contains(query.text)) {
        return Match::kInside;
    }
    if (matches_scattered(name, query.joined)) {
        return Match::kScattered;
    }
    return Match::kNone;
}

}  // namespace

NameIndex::NameIndex(std::vector<Findable> items) {
    entries_.reserve(items.size());
    for (Findable& item : items) {
        Folded name = fold(item.result.title);
        Folded other_name = fold(item.other_name);
        entries_.push_back({std::move(item.result), std::move(name), std::move(other_name)});
    }
}

std::vector<Result> NameIndex::find(std::string_view query, std::size_t limit) const {
    SearchText wanted;
    wanted.text = fold(query).text;
    if (wanted.text.empty()) {
        return {};
    }
    wanted.words = split_words(wanted.text);
    for (const std::string_view word : wanted.words) {
        wanted.joined.append(word);
    }

    struct Hit {
        Match match;
        const Entry* entry;
    };
    std::vector<Hit> hits;
    for (const Entry& entry : entries_) {
        Match best = match(entry.name, wanted);
        if (!entry.other_name.text.empty()) {
            best = std::min(best, match(entry.other_name, wanted));
        }
        if (best != Match::kNone) {
            hits.push_back({best, &entry});
        }
    }

    // Among equal matches, the shorter name is the closer one.
    const auto order = [](const Hit& hit) {
        return std::tuple(hit.match, hit.entry->name.text.size(),
                          std::string_view(hit.entry->name.text),
                          std::string_view(hit.entry->result.value));
    };
    const auto count = std::min(limit, hits.size());
    const auto middle = hits.begin() + static_cast<std::ptrdiff_t>(count);
    std::ranges::partial_sort(hits, middle, {}, order);

    std::vector<Result> results;
    results.reserve(count);
    for (const Hit& hit : hits | std::views::take(count)) {
        results.push_back(hit.entry->result);
    }
    return results;
}

std::optional<Result> NameIndex::find_first(const std::function<bool(const Result&)>& test) const {
    const auto found = std::ranges::find_if(entries_, test, &Entry::result);
    return found == entries_.end() ? std::nullopt : std::optional(found->result);
}

}  // namespace mll
