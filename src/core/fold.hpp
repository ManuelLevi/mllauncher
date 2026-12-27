#pragma once

#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

namespace mll {

/// Text prepared for searching: lower case, no accents, and every run of
/// punctuation or spaces turned into one space. "São-Paulo" becomes "sao paulo".
struct Folded {
    std::string text;
    std::vector<std::size_t> word_starts;  ///< Positions in `text`. "QuickTime" has two words.
};

Folded fold(std::string_view utf8);

}  // namespace mll
