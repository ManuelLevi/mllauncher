// Draws the menu in memory, without opening a window.
// Run with a folder as argument to save the pictures there.
#include "ui/menu_view.hpp"

#include <optional>
#include <string>
#include <vector>

#include "check.hpp"
#include "platform/apps.hpp"
#include "platform/menu_window.hpp"

namespace {

using mll::Menu;
using mll::MenuView;
using mll::Result;

constexpr int kDensity = 2;

struct Color {
    Uint8 r = 0;
    Uint8 g = 0;
    Uint8 b = 0;
    Uint8 a = 0;
    bool operator==(const Color&) const = default;
};

Color pixel(SDL_Surface& picture, int x, int y) {
    Color color;
    CHECK(SDL_ReadSurfacePixel(&picture, x, y, &color.r, &color.g, &color.b, &color.a));
    return color;
}

/// Counts pixels in an area, given in points, that differ from the side margin.
/// The glass lights each row evenly, except near the edge of the picture.
int painted(SDL_Surface& picture, SDL_Rect area) {
    int count = 0;
    for (int y = area.y * kDensity; y < (area.y + area.h) * kDensity; ++y) {
        const Color background = pixel(picture, 17 * kDensity, y);
        for (int x = area.x * kDensity; x < (area.x + area.w) * kDensity; ++x) {
            count += pixel(picture, x, y) == background ? 0 : 1;
        }
    }
    return count;
}

std::vector<Result> made_up_results(const std::string& query) {
    if (query.starts_with("made")) {
        return {{.title = "Made-up Mail", .detail = "/Applications", .value = ""},
                {.title = "Made-up São João", .detail = "~/Applications", .value = ""},
                {.title = "Made-up app with a name that is far too long to fit in one single row "
                          "of the list, so its end is cut",
                 .detail = "/Applications/Utilities",
                 .value = ""}};
    }
    if (query.starts_with("100")) {
        return {
            {.title = "85.35 EUR", .detail = "Rate of 27 Dec · exchangerate-api.com", .value = ""}};
    }
    return {};
}

}  // namespace

int main(int argc, char** argv) {
    CHECK(TTF_Init());
    {
        const mll::Theme dark = mll::theme_at(12 * 60, 7 * 60, false);
        const mll::Theme light = mll::theme_at(12 * 60, 7 * 60, true);
        // Icons are red squares here. Those of files are still loading.
        std::vector<int> icon_sizes;
        const mll::SurfacePtr icon(SDL_CreateSurface(48, 48, SDL_PIXELFORMAT_ARGB8888));
        CHECK(SDL_FillSurfaceRect(icon.get(), nullptr, 0xFFFF0000));
        auto view = MenuView::create(mll::platform::ui_font(),
                                     [&](const std::string& path, int size) -> SDL_Surface* {
                                         icon_sizes.push_back(size);
                                         return path.ends_with(".app") ? icon.get() : nullptr;
                                     });
        CHECK(view.has_value());
        const auto draw = [&](const Menu& menu, const mll::Theme& theme, const std::string& name) {
            mll::SurfacePtr picture =
                mll::platform::create_picture(MenuView::picture_size(menu, kDensity));
            CHECK(picture != nullptr);
            CHECK(view->draw(*picture, menu, theme, kDensity));
            CHECK(picture->w == MenuView::kWidth * kDensity);
            CHECK(picture->h == MenuView::height(menu) * kDensity);
            if (argc > 1) {
                const std::string file = std::string(argv[1]) + "/" + name + ".bmp";
                CHECK(SDL_SaveBMP(picture.get(), file.c_str()));
            }
            return picture;
        };
        // Without the edge of the glass and the divider.
        constexpr int kTop = 4;
        constexpr int kInner = MenuView::kBoxHeight - 2 * kTop;

        Menu menu;
        menu.add_source(made_up_results);

        // Nothing typed: only the box with its hint.
        CHECK(MenuView::height(menu) == MenuView::kBoxHeight);
        const mll::SurfacePtr empty = draw(menu, dark, "1_empty");
        CHECK(painted(*empty, {20, kTop, 24, kInner}) > 0);                     // The logo.
        CHECK(painted(*empty, {MenuView::kTextStart, kTop, 300, kInner}) > 0);  // The hint.

        // Results: one row each, and clicks land on the right one.
        menu.type("made");
        menu.select_next();
        const mll::SurfacePtr results = draw(menu, dark, "2_results");
        CHECK(menu.results().size() == 3);
        CHECK(MenuView::height(menu) > MenuView::kBoxHeight);
        for (int row = 0; row < 3; ++row) {
            CHECK(painted(*results, {20, MenuView::kBoxHeight + 9 + row * 40, 200, 40}) > 0);
        }
        CHECK(!MenuView::row_at(menu, 10));
        CHECK(MenuView::row_at(menu, MenuView::kBoxHeight + 20) == 0U);
        CHECK(MenuView::row_at(menu, MenuView::kBoxHeight + 100) == 2U);
        CHECK(!MenuView::row_at(menu, 400));
        draw(menu, light, "3_light");

        menu.clear();
        menu.type("100 usd to eur");
        draw(menu, dark, "4_money");

        // An answer sits on the same line as the sum, also when the sum is long.
        menu.add_answerer([](const std::string& query) {
            return query.ends_with("350")
                       ? std::optional(Result{.title = "= 70", .detail = "", .value = "70"})
                       : std::nullopt;
        });
        menu.clear();
        menu.type("20% of 350");
        CHECK(MenuView::height(menu) == MenuView::kBoxHeight);
        CHECK(painted(*draw(menu, dark, "5_sum"), {MenuView::kTextStart + 145, kTop, 60, kInner}) >
              0);
        for (int i = 0; i < 20; ++i) {
            menu.type(" + 20% of 350");
        }
        const mll::SurfacePtr long_sum = draw(menu, dark, "6_long_sum");
        CHECK(painted(*long_sum, {MenuView::kWidth - 45, kTop, 25, kInner}) > 0);
        CHECK(painted(*long_sum, {MenuView::kWidth - 19, kTop, 4, kInner}) == 0);

        // Long text stays inside the side margins and keeps the caret in view.
        menu.clear();
        for (int i = 0; i < 20; ++i) {
            menu.type("a long made-up sentence ");
        }
        const mll::SurfacePtr long_text = draw(menu, dark, "7_long");
        CHECK(menu.results().empty());
        CHECK(painted(*long_text, {15, kTop, 4, kInner}) == 0);
        CHECK(painted(*long_text, {45, kTop, MenuView::kTextStart - 45, kInner}) == 0);
        CHECK(painted(*long_text, {MenuView::kWidth - 19, kTop, 4, kInner}) == 0);
        CHECK(painted(*long_text, {MenuView::kWidth - 23, kTop, 3, kInner}) > 0);

        // A click finds the letter under it, also in a long text that is scrolled.
        const auto click = [&](float x) { return view->text_position(menu, x); };
        const std::size_t size = menu.query().text().size();
        CHECK(click(MenuView::kWidth) == size);
        CHECK(click(0) > 300 && click(0) < click(300) && click(300) < size);
        const std::size_t middle = click(300);
        menu.edit([&](mll::Query& query) { query.move_to(middle, false); });
        draw(menu, dark, "8_caret_inside");
        CHECK(click(300) == middle);  // The text stays where it was.
        menu.edit([](mll::Query& query) { query.move_to(0, false); });
        draw(menu, dark, "9_caret_at_start");
        CHECK(click(0) == 0 && click(MenuView::kTextStart + 1) == 0);

        // Every place in a short text: its own caret is the closest one.
        menu.clear();
        menu.type("São 🙂 file.txt");
        draw(menu, dark, "10_short");
        const SDL_Rect empty_part = view->empty_part_of_box(menu);
        CHECK(empty_part.x > 100 && empty_part.x < 300);
        CHECK(empty_part.x + empty_part.w == MenuView::kWidth);
        CHECK(empty_part.h == MenuView::kBoxHeight);
        CHECK(click(static_cast<float>(empty_part.x - 20)) == menu.query().text().size());
        std::size_t last = 0;
        for (int x = 0; x <= empty_part.x; ++x) {
            const std::size_t position = click(static_cast<float>(x));
            CHECK(position == last || position == menu.query().after(last));
            last = position;
        }
        CHECK(last == menu.query().text().size());

        // Selected text gets a mark behind it, and no caret.
        menu.edit([](mll::Query& query) { query.select_all(); });
        draw(menu, dark, "11_selected");
        draw(menu, light, "12_selected_light");

        // A text that fills the box leaves no empty part.
        for (int i = 0; i < 20; ++i) {
            menu.type("a long made-up sentence ");
        }
        draw(menu, dark, "13_full");
        CHECK(view->empty_part_of_box(menu).x == MenuView::kWidth);
        CHECK(view->empty_part_of_box(menu).w == 0);

        // Text without anything to see is no reason to stop drawing.
        for (const std::string invisible : {"\u200B", "\uFEFF", " "}) {
            Menu odd;
            odd.add_source([&](const std::string&) {
                return std::vector<Result>{{.title = invisible, .detail = invisible, .value = ""},
                                           {.title = "Calendar", .detail = "", .value = ""}};
            });
            odd.type(invisible);
            draw(odd, dark, "14_invisible");
        }

        // Apps have their icon, our own commands have the logo, and answers have nothing.
        Menu mixed;
        mixed.add_source([](const std::string&) {
            using Action = Result::Action;
            return std::vector<Result>{
                {.title = "App", .detail = "", .value = "/Made up.app"},
                {.title = "Loading", .detail = "", .value = "/made up.txt"},
                {.title = "Quit", .detail = "", .action = Action::kRunCommand, .value = "quit"},
                {.title = "Copied", .detail = "", .action = Action::kPasteClip, .value = "1"}};
        });
        mixed.type("x");
        icon_sizes.clear();
        const mll::SurfacePtr rows = draw(mixed, dark, "15_icons");
        CHECK((icon_sizes == std::vector<int>{48, 48}));
        const auto icon_pixels = [&](int row) {
            return painted(*rows, {20, MenuView::kBoxHeight + 9 + row * 40 + 8, 24, 24});
        };
        const Color red = pixel(*rows, 32 * kDensity, (MenuView::kBoxHeight + 9 + 20) * kDensity);
        CHECK(red.r > 200 && red.g < 60 && red.b < 60);
        CHECK(icon_pixels(1) == 0 && icon_pixels(3) == 0);
        CHECK(icon_pixels(2) > 1000 && icon_pixels(2) < 48 * 48);

        // The whole empty box can be dragged.
        menu.clear();
        CHECK(view->empty_part_of_box(menu).w == MenuView::kWidth);
    }
    TTF_Quit();
    return 0;
}
