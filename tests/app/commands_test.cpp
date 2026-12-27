#include "app/commands.hpp"

#include <algorithm>
#include <string_view>

#include "check.hpp"
#include "core/fold.hpp"

int main() {
    const auto commands = mll::commands::all("/made/up/settings.txt");
    const auto has_value = [&](std::string_view value) {
        return std::ranges::count(commands, value,
                                  [](const mll::Findable& item) { return item.result.value; }) == 1;
    };
    CHECK(has_value("/made/up/settings.txt"));
    CHECK(has_value(mll::commands::kForgetCopies));
    CHECK(has_value(mll::commands::kQuit));
    CHECK(has_value(mll::commands::kDarkLook) && has_value(mll::commands::kLightLook) &&
          has_value(mll::commands::kSystemLook));

    // "clip" lists the copied texts. Nobody should delete them by pressing Enter there.
    for (const mll::Findable& item : commands) {
        CHECK(!item.result.title.empty());
        for (const std::string_view name :
             {std::string_view(item.result.title), std::string_view(item.other_name)}) {
            CHECK(!mll::fold(name).text.starts_with("clip"));
        }
    }
    return 0;
}
