// Works in a folder of its own, next to the test.
#include "app/menu_place.hpp"

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <string>

#include "check.hpp"

namespace fs = std::filesystem;
using mll::MenuPlace;

namespace {

const fs::path kFolder = "menu_place_test_data";
const std::string kFolderName = kFolder.string() + "/";

constexpr SDL_Point kMenu = {680, 400};
constexpr SDL_Rect kLaptop = {0, 30, 1512, 900};
constexpr SDL_Rect kLeftScreen = {-1366, 200, 1366, 740};

bool is_near(SDL_Point a, SDL_Point b) {
    return std::abs(a.x - b.x) <= 1 && std::abs(a.y - b.y) <= 1;
}

bool is_inside(SDL_Point corner, const SDL_Rect& area) {
    return corner.x >= area.x && corner.y >= area.y && corner.x + kMenu.x <= area.x + area.w &&
           corner.y + kMenu.y <= area.y + area.h;
}

SDL_Point saved_place(const std::string& text) {
    std::ofstream(kFolder / "menu-place.txt", std::ios::binary) << text;
    MenuPlace place(kFolderName);
    place.load();
    return place.on(kLaptop, kMenu);
}

}  // namespace

int main() {
    fs::remove_all(kFolder);
    fs::create_directory(kFolder);

    // Before it is ever dragged: in the middle, a little up, on any screen.
    MenuPlace place(kFolderName);
    place.load();
    const SDL_Point first = place.on(kLaptop, kMenu);
    CHECK(first.x == (1512 - 680) / 2);
    CHECK(first.y > kLaptop.y && first.y < kLaptop.y + (900 - 400) / 2);
    CHECK(is_inside(place.on(kLeftScreen, kMenu), kLeftScreen));

    // Dragged: it comes back to the same place, also after a new start.
    const SDL_Point dragged = {100, 60};
    place.remember(kLaptop, kMenu, dragged);
    CHECK(is_near(place.on(kLaptop, kMenu), dragged));
    MenuPlace later(kFolderName);
    later.load();
    CHECK(is_near(later.on(kLaptop, kMenu), dragged));
    CHECK(is_inside(later.on(kLeftScreen, kMenu), kLeftScreen));

    // Dragged partly outside: it opens at the edge.
    place.remember(kLaptop, kMenu, {-300, 890});
    CHECK((is_near(place.on(kLaptop, kMenu), {0, 530})));

    // A screen smaller than the menu: its top left corner is what shows.
    const SDL_Rect tiny = {10, 20, 300, 200};
    place.remember(tiny, kMenu, {50, 60});
    const SDL_Point corner = place.on(tiny, kMenu);
    CHECK(corner.x == 10 && corner.y == 20);

    // A damaged file counts as none.
    for (const char* text : {"", "0.2", "abc", "0.2 7", "-1 0.5", "nan nan", "0.2 abc"}) {
        CHECK(is_near(saved_place(text), first));
    }
    CHECK(!is_near(saved_place("0.2 0.3"), first));

    // A folder that is gone does no harm.
    fs::remove_all(kFolder);
    place.remember(kLaptop, kMenu, dragged);
    CHECK(is_near(place.on(kLaptop, kMenu), dragged));
}
