#include "core/name_index.hpp"

#include <string>
#include <vector>

#include "check.hpp"

namespace {

using mll::NameIndex;
using Names = std::vector<std::string>;

mll::Findable app(const std::string& name, const std::string& other_name = "") {
    return {.result = {.title = name, .detail = "/Apps", .value = "/Apps/" + name + ".app"},
            .other_name = other_name};
}

Names find(const NameIndex& index, const std::string& query, std::size_t limit = 10) {
    Names names;
    for (const mll::Result& result : index.find(query, limit)) {
        names.push_back(result.title);
    }
    return names;
}

}  // namespace

int main() {
    const NameIndex index({
        app("Visual Studio Code"),
        app("Calculadora", "Calculator"),
        app("Calendar"),
        app("Xcode"),
        app("Codeshot"),
        app("Code"),
        app("Café Notes"),
        app("QuickTime Player"),
    });

    // Exact, then prefix, then start of a word, then inside a word.
    CHECK((find(index, "code") == Names{"Code", "Codeshot", "Visual Studio Code", "Xcode"}));
    CHECK((find(index, "code", 2) == Names{"Code", "Codeshot"}));

    // Initials, words in any order, and letters in order.
    CHECK((find(index, "vsc") == Names{"Visual Studio Code"}));
    CHECK((find(index, "qtp") == Names{"QuickTime Player"}));
    CHECK((find(index, "code vis") == Names{"Visual Studio Code"}));
    CHECK((find(index, "vscode") == Names{"Visual Studio Code"}));

    // Case, accents, spaces and the other name of an app.
    CHECK((find(index, "  CAFE ") == Names{"Café Notes"}));
    CHECK((find(index, "calculator") == Names{"Calculadora"}));
    CHECK((find(index, "cal") == Names{"Calendar", "Calculadora"}));

    // The result comes back whole.
    CHECK((index.find("xcode", 1) == std::vector<mll::Result>{{.title = "Xcode",
                                                               .detail = "/Apps",
                                                               .action = mll::Result::Action::kOpen,
                                                               .value = "/Apps/Xcode.app"}}));

    // Nothing typed, nothing found, no room.
    CHECK(find(index, "").empty());
    CHECK(find(index, " - ").empty());
    CHECK(find(index, "zzz").empty());
    CHECK(find(index, "code", 0).empty());
    CHECK(find(NameIndex(), "code").empty());
    return 0;
}
