#pragma once

#include <string>

namespace mll {

/// One row of the menu, and what Enter does with it.
struct Result {
    enum class Action {
        kOpen,        ///< Opens `value`, the path of an app, file or folder.
        kCopy,        ///< Copies `value` to the clipboard.
        kPasteClip,   ///< Pastes the item of the clipboard history with the id `value`.
        kRunCommand,  ///< Runs the menu's own command `value`.
    };

    std::string title;
    std::string detail;  ///< Shown dimmed at the end of the row.
    Action action = Action::kOpen;
    std::string value;

    bool operator==(const Result&) const = default;
};

}  // namespace mll
