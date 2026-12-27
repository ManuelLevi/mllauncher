#pragma once

#include <optional>
#include <string>

namespace mll {

/// Everything in a small file. Nothing if it cannot be read; SDL_GetError() has
/// the reason.
std::optional<std::string> read_text_file(const std::string& path);

}  // namespace mll
