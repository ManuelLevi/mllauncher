#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>

#include "app/app.hpp"

int main(int, char**) {
    mll::App app;
    if (!app.init()) {
        SDL_LogCritical(SDL_LOG_CATEGORY_APPLICATION, "mllauncher could not start: %s",
                        SDL_GetError());
        return 1;
    }
    app.run();
    return 0;
}
