#pragma once

#include <compare>
#include <string>

#include "ui/surface.hpp"

namespace mll::platform {

struct IconRequest {
    std::string path;
    int size = 0;       ///< Width and height in pixels.
    bool dark = false;  ///< Some icons have a dark version.

    auto operator<=>(const IconRequest&) const = default;
};

/// The system's picture of an app, a folder or a kind of file. Its colours are
/// multiplied by its opacity. Never looks into a file.
/// Slow the first time, so call it on any thread but the main one.
SurfacePtr load_icon(const IconRequest& icon);

}  // namespace mll::platform
