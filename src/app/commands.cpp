#include "app/commands.hpp"

#include <utility>

#include "platform/files.hpp"

namespace mll::commands {

std::vector<Findable> all(const std::string& settings_path) {
    std::vector<Findable> found;
    found.push_back({.result = {.title = "mllauncher settings",
                                .detail = "Text file",
                                .action = Result::Action::kOpen,
                                .value = settings_path},
                     .other_name = ""});
    // Its name must not start with "clip": that lists the copied texts, one Enter away from this.
    found.push_back({.result = {.title = "Forget all copied text",
                                .detail = "Clipboard history",
                                .action = Result::Action::kRunCommand,
                                .value = std::string(kForgetCopies)},
                     .other_name = ""});
    if (!platform::guarded_folders().empty()) {
        found.push_back({.result = {.title = "Search Desktop, Documents and Downloads too",
                                    .detail = "Allow it in System Settings",
                                    .action = Result::Action::kRunCommand,
                                    .value = std::string(kAllowFiles)},
                         .other_name = "Allow file search"});
    }
    const auto add_look = [&](std::string title, std::string other_name, std::string_view command) {
        found.push_back({.result = {.title = std::move(title),
                                    .detail = "How mllauncher looks",
                                    .action = Result::Action::kRunCommand,
                                    .value = std::string(command)},
                         .other_name = std::move(other_name)});
    };
    add_look("Dark mode", "Dark look or theme", kDarkLook);
    add_look("Light mode", "Light look or theme", kLightLook);
    add_look("Same dark or light mode as the Mac", "System look or theme", kSystemLook);
    found.push_back({.result = {.title = "Quit mllauncher",
                                .detail = "",
                                .action = Result::Action::kRunCommand,
                                .value = std::string(kQuit)},
                     .other_name = ""});
    return found;
}

}  // namespace mll::commands
