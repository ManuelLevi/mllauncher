#pragma once

#include <string>
#include <string_view>
#include <vector>

#include "core/name_index.hpp"

namespace mll::commands {

/// The values of the results that run something in the app itself.
inline constexpr std::string_view kQuit = "quit";
inline constexpr std::string_view kForgetCopies = "forget copies";
inline constexpr std::string_view kAllowFiles = "allow files";
inline constexpr std::string_view kDarkLook = "dark look";
inline constexpr std::string_view kLightLook = "light look";
inline constexpr std::string_view kSystemLook = "system look";

/// What the menu can do besides opening apps, to be found by name.
std::vector<Findable> all(const std::string& settings_path);

}  // namespace mll::commands
