#pragma once

namespace mll::platform {

/// Makes the system start this app when the user logs in, or stops that. Does
/// nothing if it is already right, if the user switched the app off in the
/// system's own settings, or if this copy is not installed: one in a build
/// folder would be gone some day.
/// Asks the system, so call it when the app starts or the setting changes, not
/// more often.
void set_start_at_login(bool on);

}  // namespace mll::platform
