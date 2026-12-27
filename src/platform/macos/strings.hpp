#pragma once

#import <Foundation/Foundation.h>

#include <string>

namespace mll::platform {

inline NSString* to_ns(const std::string& text) { return @(text.c_str()); }

inline std::string to_utf8(NSString* text) { return text.UTF8String ? text.UTF8String : ""; }

}  // namespace mll::platform
