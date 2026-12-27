#pragma once

#include <functional>
#include <optional>
#include <string>

namespace mll::platform {

/// Fetches a small text from the internet, without cookies or anything that
/// identifies the user. Calls `on_done` later on the main thread, with nothing
/// if it failed.
void download(const std::string& address,
              std::function<void(std::optional<std::string> text)> on_done);

}  // namespace mll::platform
