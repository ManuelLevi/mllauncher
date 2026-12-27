#pragma once

#include <functional>

namespace mll::platform {

/// Calls `on_press` (on the main thread) whenever Control+Space is pressed in
/// any app. Returns false if the system refuses the shortcut.
bool register_hotkey(std::function<void()> on_press);

}  // namespace mll::platform
