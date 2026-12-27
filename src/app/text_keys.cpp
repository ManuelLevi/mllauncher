#include "app/text_keys.hpp"

namespace mll {
namespace {

#ifdef __APPLE__
constexpr SDL_Keymod kWordKey = SDL_KMOD_ALT;
constexpr SDL_Keymod kWholeLineKey = SDL_KMOD_GUI;
#else
constexpr SDL_Keymod kWordKey = SDL_KMOD_CTRL;
constexpr SDL_Keymod kWholeLineKey = SDL_KMOD_NONE;
#endif

Query::Step step_with(SDL_Keymod held) {
    if ((held & kWholeLineKey) != 0) {
        return Query::Step::kAll;
    }
    return (held & kWordKey) != 0 ? Query::Step::kWord : Query::Step::kCharacter;
}

}  // namespace

void edit_with_key(Query& query, SDL_Keycode key, SDL_Keymod held) {
    const Query::Step step = step_with(held);
    const bool selecting = (held & SDL_KMOD_SHIFT) != 0;
    switch (key) {
        case SDLK_LEFT:
            query.move_left(step, selecting);
            break;
        case SDLK_RIGHT:
            query.move_right(step, selecting);
            break;
        case SDLK_HOME:
            query.move_left(Query::Step::kAll, selecting);
            break;
        case SDLK_END:
            query.move_right(Query::Step::kAll, selecting);
            break;
        case SDLK_BACKSPACE:
            query.erase_left(step);
            break;
        case SDLK_DELETE:
            query.erase_right(step);
            break;
        default:
            break;
    }
}

}  // namespace mll
