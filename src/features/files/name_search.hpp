#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory_resource>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

/// Finds names in one long text of names, many millions of letters at a time.
/// Each name in it ends with a zero. A name with accents is followed by "/",
/// the same name without them, and a zero.
namespace mll {

void append_name(std::pmr::string& names, std::string_view name);

/// The name that starts here, or "" after the end.
std::string_view name_at(std::string_view names, std::size_t start);

/// What somebody typed. Case, accents and punctuation do not matter.
struct NameQuery {
    std::string text;
    std::vector<std::string> words;  ///< The longest one first.
};

/// Nothing for less than two letters.
std::optional<NameQuery> read_name_query(std::string_view typed);

struct NameHit {
    std::uint32_t rank;      ///< Lower is better.
    std::uint32_t source;    ///< Tells which text it was found in.
    std::uint32_t position;  ///< Where the name starts in that text.
};

/// The best hits so far. Of two equal ones, the first one added stays ahead.
class BestNameHits {
  public:
    explicit BestNameHits(std::size_t limit) : limit_(limit) { hits_.reserve(limit + 1); }

    [[nodiscard]] bool has_room_for(std::uint32_t rank) const {
        return hits_.size() < limit_ || rank < hits_.back().rank;
    }

    void add(NameHit hit) {
        hits_.insert(std::ranges::upper_bound(hits_, hit.rank, {}, &NameHit::rank), hit);
        if (hits_.size() > limit_) {
            hits_.pop_back();
        }
    }

    [[nodiscard]] const std::vector<NameHit>& hits() const { return hits_; }

  private:
    std::size_t limit_;
    std::vector<NameHit> hits_;
};

/// Says whether the name at a position still counts.
using IsCurrentName = std::function<bool(std::size_t position)>;

/// Adds the names in `text` that match. Without `is_current`, all of them count.
void search_names(std::string_view text, std::size_t source, const NameQuery& query,
                  BestNameHits& best, const IsCurrentName& is_current = {});

/// Does the jobs 0 to `count` - 1, in any order or at the same time.
using RunJobs = std::function<void(std::size_t count, const std::function<void(std::size_t)>& job)>;

/// Like search_names(), for a very long text: cuts it into parts and searches
/// them as jobs. The best hits first.
std::vector<NameHit> search_long_names(std::string_view text, const NameQuery& query,
                                       std::size_t limit, const RunJobs& run_jobs,
                                       const IsCurrentName& is_current);

}  // namespace mll
