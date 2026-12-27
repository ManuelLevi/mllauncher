#include "core/menu.hpp"

#include <algorithm>
#include <iterator>
#include <utility>

namespace mll {

void Menu::add_answerer(Answerer answerer) { answerers_.push_back(std::move(answerer)); }

void Menu::add_source(Source source) { sources_.push_back(std::move(source)); }

void Menu::set_start_list(std::function<std::vector<Result>()> list) {
    start_list_ = std::move(list);
}

void Menu::edit(const std::function<void(Query&)>& change) {
    const std::string before = query_.text();
    change(query_);
    if (query_.text() != before) {
        look_up();
    }
}

void Menu::type(std::string_view utf8) {
    edit([utf8](Query& query) { query.insert(utf8); });
}

void Menu::clear() {
    query_.clear();
    look_up();
}

void Menu::refresh() {
    const std::optional<std::size_t> row = selected_;
    const std::string value = row ? results_[*row].value : "";
    look_up();
    // The user may be about to press Enter.
    if (row && *row < results_.size() && results_[*row].value == value) {
        selected_ = row;
    }
}

void Menu::look_up() {
    answer_.reset();
    results_.clear();
    selected_.reset();
    if (query_.empty()) {
        if (start_list_) {
            results_ = start_list_();
        }
        return;
    }
    for (const Answerer& answerer : answerers_) {
        answer_ = answerer(query_.text());
        if (answer_) {
            return;
        }
    }

    std::vector<std::vector<Result>> found;
    std::size_t count = 0;
    for (const Source& source : sources_) {
        found.push_back(source(query_.text()));
        count += found.back().size();
    }
    for (; count > kMaxResults; --count) {
        // Among equals, the later source gives up a result first.
        std::ranges::max_element(found.rbegin(), found.rend(), {}, &std::vector<Result>::size)
            ->pop_back();
    }
    for (std::vector<Result>& results : found) {
        std::ranges::move(results, std::back_inserter(results_));
    }
    select(0);
}

void Menu::select_next() { select(selected_ ? *selected_ + 1 : 0); }

void Menu::select_previous() {
    if (selected_ && *selected_ > 0) {
        --*selected_;
    } else if (query_.empty()) {
        selected_.reset();
    }
}

void Menu::select(std::size_t row) {
    if (row < results_.size()) {
        selected_ = row;
    }
}

const Result* Menu::chosen() const {
    if (answer_) {
        return &*answer_;
    }
    return selected_ ? &results_[*selected_] : nullptr;
}

}  // namespace mll
