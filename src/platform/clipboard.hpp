#pragma once

#include <cstddef>
#include <functional>
#include <memory>
#include <string>
#include <string_view>

namespace mll::platform {

/// Notices what is copied, and pastes. Use it on the main thread only.
class Clipboard {
  public:
    /// The clipboard that all apps share.
    Clipboard();
    /// Another clipboard, by the name the system gave it. For tests.
    explicit Clipboard(const std::string& name);
    ~Clipboard();
    Clipboard(const Clipboard&) = delete;
    Clipboard& operator=(const Clipboard&) = delete;

    /// Calls `on_copy` within a second after an app copies text. Leaves out what is there
    /// already, what apps mark as private or passing, and texts of more than `max_bytes`.
    void watch(std::size_t max_bytes, std::function<void(std::string_view text)> on_copy);
    void stop_watching();

    /// Puts `text` on the clipboard; watch() does not report it. On the shared clipboard it also
    /// presses Command+V for the app in use a moment later, if the user has allowed that.
    void paste(const std::string& text);

  private:
    struct State;
    std::unique_ptr<State> state_;
};

}  // namespace mll::platform
