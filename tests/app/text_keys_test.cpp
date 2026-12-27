// Uses the keys of a Mac on a Mac, and the ones of Windows and Linux elsewhere.
#include "app/text_keys.hpp"

#include <string>

#include "check.hpp"

using mll::edit_with_key;
using mll::Query;

namespace {

#ifdef __APPLE__
constexpr SDL_Keymod kWord = SDL_KMOD_LALT;
#else
constexpr SDL_Keymod kWord = SDL_KMOD_LCTRL;
#endif

std::string after(SDL_Keycode key, SDL_Keymod held) {
    Query query;
    query.insert("one two three");
    query.move_to(7, false);
    edit_with_key(query, key, held);
    return query.has_selection() ? "[" + query.selected_text() + "]"
                                 : query.text() + " " + std::to_string(query.caret());
}

}  // namespace

int main() {
    CHECK(after(SDLK_LEFT, SDL_KMOD_NONE) == "one two three 6");
    CHECK(after(SDLK_RIGHT, SDL_KMOD_NONE) == "one two three 8");
    CHECK(after(SDLK_LEFT, kWord) == "one two three 4");
    CHECK(after(SDLK_RIGHT, kWord) == "one two three 13");
    CHECK(after(SDLK_HOME, SDL_KMOD_NONE) == "one two three 0");
    CHECK(after(SDLK_END, SDL_KMOD_NONE) == "one two three 13");
    CHECK(after(SDLK_BACKSPACE, SDL_KMOD_NONE) == "one tw three 6");
    CHECK(after(SDLK_DELETE, SDL_KMOD_NONE) == "one twothree 7");
    CHECK(after(SDLK_BACKSPACE, kWord) == "one  three 4");
    CHECK(after(SDLK_DELETE, kWord) == "one two 7");

    CHECK(after(SDLK_LEFT, SDL_KMOD_LSHIFT) == "[o]");
    CHECK(after(SDLK_RIGHT, SDL_KMOD_RSHIFT) == "[ ]");
    CHECK(after(SDLK_LEFT, kWord | SDL_KMOD_LSHIFT) == "[two]");
    CHECK(after(SDLK_HOME, SDL_KMOD_LSHIFT) == "[one two]");
    CHECK(after(SDLK_END, SDL_KMOD_LSHIFT) == "[ three]");

    CHECK(after(SDLK_F5, SDL_KMOD_LSHIFT) == "one two three 7");
#ifdef __APPLE__
    CHECK(after(SDLK_LEFT, SDL_KMOD_LGUI) == "one two three 0");
    CHECK(after(SDLK_RIGHT, SDL_KMOD_RGUI) == "one two three 13");
    CHECK(after(SDLK_BACKSPACE, SDL_KMOD_LGUI) == " three 0");
    CHECK(after(SDLK_RIGHT, SDL_KMOD_LGUI | SDL_KMOD_LSHIFT) == "[ three]");
#endif
    return 0;
}
