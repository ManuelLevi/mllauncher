#include "app/text_file.hpp"

#include <SDL3/SDL.h>

#include <cstddef>
#include <memory>

namespace mll {

std::optional<std::string> read_text_file(const std::string& path) {
    std::size_t size = 0;
    const std::unique_ptr<char, decltype(&SDL_free)> text(
        static_cast<char*>(SDL_LoadFile(path.c_str(), &size)), SDL_free);
    return text ? std::optional(std::string(text.get(), size)) : std::nullopt;
}

}  // namespace mll
