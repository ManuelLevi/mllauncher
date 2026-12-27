#import <Carbon/Carbon.h>

#include <utility>

#include "platform/hotkey.hpp"

namespace mll::platform {
namespace {

constexpr EventHotKeyID kHotkeyId = {.signature = 'mlln', .id = 1};

std::function<void()>& callback() {
    static std::function<void()> on_press;
    return on_press;
}

OSStatus on_hotkey(EventHandlerCallRef, EventRef, void*) {
    if (callback()) {
        callback()();
    }
    return noErr;
}

}  // namespace

bool register_hotkey(std::function<void()> on_press) {
    callback() = std::move(on_press);

    const EventTypeSpec pressed = {.eventClass = kEventClassKeyboard,
                                   .eventKind = kEventHotKeyPressed};
    const EventTargetRef target = GetEventDispatcherTarget();
    EventHotKeyRef hotkey = nullptr;
    return InstallEventHandler(target, on_hotkey, 1, &pressed, nullptr, nullptr) == noErr &&
           RegisterEventHotKey(kVK_Space, controlKey, kHotkeyId, target, 0, &hotkey) == noErr;
}

}  // namespace mll::platform
