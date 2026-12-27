#include "core/menu.hpp"

#include <optional>
#include <string>
#include <vector>

#include "check.hpp"

namespace {

using mll::Menu;
using mll::Result;

std::vector<Result> numbered(const std::string& name, int count) {
    std::vector<Result> results;
    for (int i = 0; i < count; ++i) {
        results.push_back({.title = name + std::to_string(i), .detail = "", .value = ""});
    }
    return results;
}

}  // namespace

int main() {
    Menu menu;
    menu.type("a");
    CHECK(menu.results().empty());
    CHECK(menu.chosen() == nullptr);
    menu.clear();

    int available = 20;
    std::string asked;
    menu.add_source([&](const std::string& query) {
        asked = query;
        return query == "both" ? numbered("first", 1) : std::vector<Result>();
    });
    menu.add_source([&](const std::string&) { return numbered("app", available); });
    CHECK(menu.results().empty());
    CHECK(asked.empty());

    // The list is never longer than the menu can show.
    menu.type("app");
    CHECK(asked == "app");
    CHECK(menu.results().size() == Menu::kMaxResults);
    CHECK(menu.chosen()->title == "app0");

    // The selection stops at both ends.
    menu.select_previous();
    CHECK(menu.selected_row() == 0U);
    for (int i = 0; i < 50; ++i) {
        menu.select_next();
    }
    CHECK(menu.selected_row() == Menu::kMaxResults - 1);
    menu.select(1000);
    CHECK(menu.selected_row() == Menu::kMaxResults - 1);

    // Typing starts again at the best match, and sources keep their order.
    menu.clear();
    CHECK(menu.query().empty());
    CHECK(menu.results().empty());
    menu.type("both");
    CHECK(menu.selected_row() == 0U);
    CHECK(menu.results().size() == Menu::kMaxResults);
    CHECK(menu.results()[0].title == "first0");
    CHECK(menu.results()[1].title == "app0");

    // Every source gets a fair share of the rows.
    Menu shared;
    shared.add_source([](const std::string&) { return numbered("app", 20); });
    shared.add_source([](const std::string&) { return numbered("window", 2); });
    shared.add_source([](const std::string&) { return numbered("file", 20); });
    shared.type("a");
    CHECK(shared.results().size() == Menu::kMaxResults);
    CHECK(shared.results()[2].title == "app2");
    CHECK(shared.results()[3].title == "window0");
    CHECK(shared.results()[4].title == "window1");
    CHECK(shared.results()[5].title == "file0");
    CHECK(shared.results()[7].title == "file2");

    // Something new to find, with the text already typed.
    available = 1;
    menu.refresh();
    CHECK(menu.results().size() == 2);
    menu.edit([](mll::Query& query) { query.erase_left(mll::Query::Step::kCharacter); });
    CHECK(asked == "bot");
    CHECK(menu.results().size() == 1);

    // The list must not change under the user's finger.
    available = 5;
    menu.refresh();
    menu.select(3);
    menu.refresh();
    CHECK(menu.selected_row() == 3U);
    available = 2;
    menu.refresh();
    CHECK(menu.selected_row() == 0U);
    available = 1;
    menu.refresh();

    // An answer takes the place of the results, until the text changes.
    menu.add_answerer([](const std::string& query) {
        return query == "sum" ? std::optional(numbered("answer", 1).front()) : std::nullopt;
    });
    menu.clear();
    menu.type("su");
    CHECK(!menu.answer());
    CHECK(menu.chosen()->title == "app0");
    menu.type("m");
    CHECK(menu.answer()->title == "answer0");
    CHECK(menu.chosen()->title == "answer0");
    CHECK(menu.results().empty());
    menu.edit([](mll::Query& query) { query.erase_left(mll::Query::Step::kCharacter); });
    CHECK(!menu.answer());
    CHECK(menu.results().size() == 1);
    menu.type("m");
    menu.clear();
    CHECK(!menu.answer());
    CHECK(menu.chosen() == nullptr);

    // With nothing typed: the start list, where nothing is selected until the user goes there.
    menu.set_start_list([] { return numbered("recent", 3); });
    menu.clear();
    CHECK(menu.results().size() == 3);
    CHECK(!menu.selected_row() && menu.chosen() == nullptr);
    menu.select_previous();
    CHECK(!menu.selected_row());
    menu.select_next();
    CHECK(menu.chosen()->title == "recent0");
    menu.select_next();
    menu.select_previous();
    CHECK(menu.selected_row() == 0U);
    menu.select_previous();
    CHECK(!menu.selected_row());
    menu.select(2);
    CHECK(menu.chosen()->title == "recent2");
    menu.type("a");
    CHECK(menu.chosen()->title == "app0");
    menu.edit([](mll::Query& query) { query.select_all(); });  // Same text, same results.
    CHECK(menu.selected_row() == 0U);
    menu.type("b");
    CHECK(menu.query().text() == "b");
    menu.clear();
    CHECK(menu.results().size() == 3 && !menu.selected_row());
    return 0;
}
