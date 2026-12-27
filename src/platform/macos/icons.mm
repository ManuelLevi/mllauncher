#include "platform/icons.hpp"

#import <AppKit/AppKit.h>
#import <UniformTypeIdentifiers/UniformTypeIdentifiers.h>
#include <sys/stat.h>

#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <optional>

#include "platform/apps.hpp"
#include "platform/files.hpp"
#include "platform/macos/cf_ptr.hpp"
#include "platform/macos/strings.hpp"

namespace mll::platform {
namespace {

/// The app itself, also for a link to it, whose icon would have a small arrow. Nothing if macOS
/// must not look into it: a link that a file search found could lead to a folder that macOS asks
/// the user about. Those among the apps, such as Safari, are fine.
std::optional<std::string> real_app(const std::string& path) {
    struct stat info = {};
    if (lstat(path.c_str(), &info) != 0) {
        return std::nullopt;
    }
    if (!S_ISLNK(info.st_mode)) {
        return path;
    }
    const bool is_among_apps =
        std::ranges::contains(app_folders(), std::filesystem::path(path).parent_path());
    return is_among_apps ? real_folder(path) : std::nullopt;
}

/// Only an app has an icon of its own. For the rest the kind is enough, so nothing is opened.
NSImage* find_icon(const std::string& path, NSString* name) {
    NSWorkspace* const system = NSWorkspace.sharedWorkspace;
    NSString* const ending = name.pathExtension;
    if ([ending isEqualToString:@"app"]) {
        const std::optional<std::string> app = real_app(path);
        return app ? [system iconForFile:to_ns(*app)]
                   : [system iconForContentType:UTTypeApplicationBundle];
    }
    struct stat info = {};
    const bool is_folder = lstat(path.c_str(), &info) == 0 && S_ISDIR(info.st_mode);
    UTType* const kind =
        [UTType typeWithFilenameExtension:ending
                         conformingToType:is_folder ? UTTypeDirectory : UTTypeData];
    return [system iconForContentType:kind.declared ? kind : is_folder ? UTTypeFolder : UTTypeData];
}

}  // namespace

SurfacePtr load_icon(const IconRequest& icon) {
    const int size = icon.size;
    SurfacePtr picture(SDL_CreateSurface(size, size, SDL_PIXELFORMAT_ARGB8888));
    if (!picture || !SDL_FillSurfaceRect(picture.get(), nullptr, 0) ||
        !SDL_SetSurfaceBlendMode(picture.get(), SDL_BLENDMODE_BLEND_PREMULTIPLIED)) {
        return nullptr;
    }
    @autoreleasepool {
        NSString* const name = to_ns(icon.path);
        const CFPtr<CGColorSpaceRef> colors(CGColorSpaceCreateWithName(kCGColorSpaceSRGB));
        const CFPtr<CGContextRef> canvas(CGBitmapContextCreate(
            picture->pixels, static_cast<std::size_t>(size), static_cast<std::size_t>(size), 8,
            static_cast<std::size_t>(picture->pitch), colors.get(),
            static_cast<std::uint32_t>(kCGImageAlphaPremultipliedFirst) |
                static_cast<std::uint32_t>(kCGBitmapByteOrder32Little)));
        if (name == nil || !canvas) {
            return nullptr;
        }
        CGContextSetInterpolationQuality(canvas.get(), kCGInterpolationHigh);
        const CGContextRef target = canvas.get();
        __block bool drawn = false;
        NSAppearance* const look = [NSAppearance
            appearanceNamed:icon.dark ? NSAppearanceNameDarkAqua : NSAppearanceNameAqua];
        [look performAsCurrentDrawingAppearance:^{
          NSRect area = NSMakeRect(0, 0, size, size);
          const CGImageRef image = [find_icon(icon.path, name) CGImageForProposedRect:&area
                                                                              context:nil
                                                                                hints:nil];
          if (image != nullptr) {
              CGContextDrawImage(target, area, image);
              drawn = true;
          }
        }];
        if (!drawn) {
            return nullptr;
        }
    }
    return picture;
}

}  // namespace mll::platform
