#pragma once

#include <CoreFoundation/CoreFoundation.h>

#include <memory>
#include <type_traits>

namespace mll::platform {

struct CFDeleter {
    void operator()(CFTypeRef object) const { CFRelease(object); }
};

/// Owns an object of the system's C libraries, such as a CGImageRef.
template <typename Ref>
using CFPtr = std::unique_ptr<std::remove_pointer_t<Ref>, CFDeleter>;

}  // namespace mll::platform
