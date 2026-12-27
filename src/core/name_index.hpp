#pragma once

#include <cstddef>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "core/fold.hpp"
#include "core/result.hpp"

namespace mll {

/// Something that is found by the title of its result.
struct Findable {
    Result result;
    std::string other_name;  ///< Also searched, or empty. Such as the name in English.
};

/// Finds apps and commands by name. Case, accents and punctuation do not matter.
class NameIndex {
  public:
    NameIndex() = default;
    explicit NameIndex(std::vector<Findable> items);

    /// Best matches first, at most `limit`. Nothing for an empty query.
    [[nodiscard]] std::vector<Result> find(std::string_view query, std::size_t limit) const;

    /// The first item that passes a test.
    [[nodiscard]] std::optional<Result> find_first(
        const std::function<bool(const Result&)>& test) const;

  private:
    struct Entry {
        Result result;
        Folded name;
        Folded other_name;
    };
    std::vector<Entry> entries_;
};

}  // namespace mll
