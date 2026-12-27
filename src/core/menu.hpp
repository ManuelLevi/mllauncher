#pragma once

#include <cstddef>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "core/query.hpp"
#include "core/result.hpp"

namespace mll {

/// What the menu holds at any moment: the typed text, and either one answer to
/// it or a list of results with one selected. Knows nothing about windows,
/// drawing or where results come from.
class Menu {
  public:
    static constexpr std::size_t kMaxResults = 8;

    /// Finds results for the typed text, best first.
    using Source = std::function<std::vector<Result>(const std::string& query)>;

    /// Works out the answer to the typed text, if it is a question.
    using Answerer = std::function<std::optional<Result>(const std::string& query)>;

    /// The first answer is shown next to the typed text, in place of the results.
    void add_answerer(Answerer answerer);

    /// Results are listed in the order the sources were added. When there are too
    /// many, the sources with the most give up their last ones.
    void add_source(Source source);

    /// What to list while nothing is typed. Nothing in it is selected at first.
    void set_start_list(std::function<std::vector<Result>()> list);

    /// Changes the typed text, its caret or its selection.
    void edit(const std::function<void(Query&)>& change);
    void type(std::string_view utf8);
    /// Starts again with nothing typed.
    void clear();
    /// Looks everything up again, for when one of them has something new.
    void refresh();

    /// These stop at the ends of the list. Above the start list, nothing is selected.
    void select_next();
    void select_previous();
    void select(std::size_t row);

    [[nodiscard]] const Query& query() const { return query_; }
    [[nodiscard]] const std::vector<Result>& results() const { return results_; }
    [[nodiscard]] std::optional<std::size_t> selected_row() const { return selected_; }
    [[nodiscard]] const std::optional<Result>& answer() const { return answer_; }
    /// What Enter runs: the answer or the selected result. nullptr when there is
    /// neither. Valid until the menu changes.
    [[nodiscard]] const Result* chosen() const;

  private:
    void look_up();

    std::vector<Answerer> answerers_;
    std::vector<Source> sources_;
    std::function<std::vector<Result>()> start_list_;
    Query query_;
    std::optional<Result> answer_;
    std::vector<Result> results_;
    std::optional<std::size_t> selected_;
};

}  // namespace mll
