#include "platform/login.hpp"

#include <SDL3/SDL.h>
#import <ServiceManagement/ServiceManagement.h>

namespace mll::platform {
namespace {

bool is_installed() {
    NSString* folder = NSBundle.mainBundle.bundlePath.stringByDeletingLastPathComponent;
    return [NSSearchPathForDirectoriesInDomains(NSApplicationDirectory, NSAllDomainsMask, YES)
        containsObject:folder];
}

}  // namespace

void set_start_at_login(bool on) {
    @autoreleasepool {
        if (!is_installed()) {
            return;
        }
        SMAppService* app = SMAppService.mainAppService;
        const SMAppServiceStatus status = app.status;
        // Before the first time, macOS may say "not found" instead of "not registered".
        const bool is_on = status == SMAppServiceStatusEnabled;
        if (on == is_on || status == SMAppServiceStatusRequiresApproval) {
            return;  // The second one means: switched off in System Settings.
        }
        NSError* error = nil;
        const bool done =
            on ? [app registerAndReturnError:&error] : [app unregisterAndReturnError:&error];
        if (!done) {
            SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "Could not change start at login: %s",
                        error.localizedDescription.UTF8String);
        }
    }
}

}  // namespace mll::platform
