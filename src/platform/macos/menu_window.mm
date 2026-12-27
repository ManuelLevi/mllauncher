#import <AppKit/AppKit.h>
#import <CoreVideo/CVPixelBuffer.h>
#import <IOSurface/IOSurfaceObjC.h>
#import <QuartzCore/QuartzCore.h>

#include <sys/mman.h>

#include <memory>
#include <utility>

#include "platform/menu_window.hpp"

/// A borderless panel that can take the keyboard while another app stays active.
@interface MenuPanel : NSPanel
/// The part that moves it when dragged, measured from the top left.
@property(nonatomic) NSRect handle;
@property(nonatomic, copy) void (^onHandlePress)(void);
@property(nonatomic, strong) CALayer* backdrop;
@property(nonatomic, strong) CALayer* picture;
/// One is on the screen while the app draws in another.
@property(nonatomic, copy) NSArray<IOSurface*>* backdropPictures;
@end

@implementation MenuPanel
- (BOOL)canBecomeKeyWindow {
    return YES;
}

- (void)sendEvent:(NSEvent*)event {
    const NSPoint place =
        NSMakePoint(event.locationInWindow.x, self.frame.size.height - event.locationInWindow.y);
    if (event.type == NSEventTypeLeftMouseDown && NSPointInRect(place, self.handle)) {
        self.onHandlePress();
        [self performWindowDragWithEvent:event];
    } else {
        [super sendEvent:event];
    }
}
@end

#include "platform/macos/cf_ptr.hpp"

namespace mll::platform {
namespace {

MenuPanel* make_panel(int width, int height, int corner_radius) {
    MenuPanel* panel = [[MenuPanel alloc]
        initWithContentRect:NSMakeRect(0, 0, width, height)
                  styleMask:NSWindowStyleMaskBorderless | NSWindowStyleMaskNonactivatingPanel
                    backing:NSBackingStoreBuffered
                      defer:YES];
    panel.releasedWhenClosed = NO;
    panel.hidesOnDeactivate = NO;
    panel.level = NSPopUpMenuWindowLevel;
    panel.collectionBehavior =
        NSWindowCollectionBehaviorCanJoinAllSpaces | NSWindowCollectionBehaviorFullScreenAuxiliary;
    panel.animationBehavior = NSWindowAnimationBehaviorNone;
    panel.opaque = NO;
    panel.backgroundColor = NSColor.clearColor;
    panel.hasShadow = YES;
    panel.contentView.wantsLayer = YES;
    panel.contentView.layer.cornerRadius = corner_radius;
    panel.contentView.layer.masksToBounds = YES;

    panel.backdrop = [CALayer layer];
    panel.backdrop.magnificationFilter = kCAFilterNearest;
    panel.picture = [CALayer layer];
    for (CALayer* layer in @[ panel.backdrop, panel.picture ]) {
        layer.autoresizingMask = kCALayerMinYMargin;  // Stays at the top when the window grows.
        [panel.contentView.layer addSublayer:layer];
    }
    return panel;
}

/// The image uses the pixels of `picture` directly and frees them at the end.
CFPtr<CGImageRef> make_image(SurfacePtr picture) {
    constexpr std::size_t kBitsPerChannel = 8;
    constexpr std::size_t kBitsPerPixel = 32;
    const auto width = static_cast<std::size_t>(picture->w);
    const auto height = static_cast<std::size_t>(picture->h);
    const auto pitch = static_cast<std::size_t>(picture->pitch);
    const void* pixels = picture->pixels;

    const CFPtr<CGColorSpaceRef> colors(CGColorSpaceCreateWithName(kCGColorSpaceSRGB));
    const CFPtr<CGDataProviderRef> provider(CGDataProviderCreateWithData(
        picture.release(), pixels, pitch * height, [](void* owner, const void*, std::size_t) {
            const SurfacePtr freed(static_cast<SDL_Surface*>(owner));
        }));
    return CFPtr<CGImageRef>(CGImageCreate(
        width, height, kBitsPerChannel, kBitsPerPixel, pitch, colors.get(),
        static_cast<CGBitmapInfo>(kCGImageAlphaPremultipliedFirst) | kCGBitmapByteOrder32Little,
        provider.get(), nullptr, false, kCGRenderingIntentDefault));
}

MenuPanel* panel_of(SDL_Window& window) {
    return (__bridge MenuPanel*)SDL_GetPointerProperty(
        SDL_GetWindowProperties(&window), SDL_PROP_WINDOW_COCOA_WINDOW_POINTER, nullptr);
}

/// Runs `changes` without the fading that macOS adds by itself.
template <typename Changes>
void change_at_once(Changes changes) {
    [CATransaction begin];
    [CATransaction setDisableActions:YES];
    changes();
    [CATransaction commit];
}

/// Shows a picture at the top of the panel.
void show(CALayer* layer, id picture, CGSize size) {
    const CGFloat top = layer.superlayer.bounds.size.height;
    layer.frame = CGRectMake(0, top - size.height, size.width, size.height);
    layer.contents = picture;
}

/// Pictures that the app and the system share, so that nothing has to be copied.
NSArray<IOSurface*>* make_shared_pictures(SDL_Point size) {
    constexpr int kCount = 3;
    NSMutableArray<IOSurface*>* pictures = [NSMutableArray array];
    for (int i = 0; i < kCount; ++i) {
        IOSurface* picture = [[IOSurface alloc] initWithProperties:@{
            IOSurfacePropertyKeyWidth : @(size.x),
            IOSurfacePropertyKeyHeight : @(size.y),
            IOSurfacePropertyKeyBytesPerElement : @(SDL_BYTESPERPIXEL(SDL_PIXELFORMAT_ARGB8888)),
            IOSurfacePropertyKeyPixelFormat : @(kCVPixelFormatType_32BGRA),
        }];
        if (picture == nil) {
            return @[];
        }
        const CFPtr<CGColorSpaceRef> colors(CGColorSpaceCreateWithName(kCGColorSpaceSRGB));
        const CFPtr<CFPropertyListRef> name(CGColorSpaceCopyPropertyList(colors.get()));
        IOSurfaceSetValue((__bridge IOSurfaceRef)picture, kIOSurfaceColorSpace, name.get());
        [pictures addObject:picture];
    }
    return pictures;
}

/// A shared picture of this size that is not on the screen.
IOSurface* free_picture(MenuPanel* panel, SDL_Point size) {
    IOSurface* last = panel.backdropPictures.lastObject;
    if (last == nil || last.width != size.x || last.height != size.y) {
        panel.backdropPictures = make_shared_pictures(size);
    }
    for (IOSurface* picture in panel.backdropPictures) {
        if (!picture.inUse && picture != panel.backdrop.contents) {
            return picture;
        }
    }
    return nil;
}

bool draw_in(IOSurface* shared, const std::function<bool(SDL_Surface& picture)>& draw) {
    [shared lockWithOptions:0 seed:nullptr];
    const SurfacePtr picture(SDL_CreateSurfaceFrom(
        static_cast<int>(shared.width), static_cast<int>(shared.height), SDL_PIXELFORMAT_ARGB8888,
        shared.baseAddress, static_cast<int>(shared.bytesPerRow)));
    const bool drawn = picture && SDL_FillSurfaceRect(picture.get(), nullptr, 0) && draw(*picture);
    [shared unlockWithOptions:0 seed:nullptr];
    return drawn;
}

}  // namespace

SDL_Window* create_menu_window(int width, int height, int corner_radius) {
    // SDL draws in the panel but does not own it, so keep it alive here.
    static MenuPanel* panel = nil;
    panel = make_panel(width, height, corner_radius);

    const SDL_PropertiesID props = SDL_CreateProperties();
    if (props == 0) {
        return nullptr;
    }
    SDL_SetPointerProperty(props, SDL_PROP_WINDOW_CREATE_COCOA_WINDOW_POINTER,
                           (__bridge void*)panel);
    SDL_SetBooleanProperty(props, SDL_PROP_WINDOW_CREATE_HIDDEN_BOOLEAN, true);
    SDL_SetBooleanProperty(props, SDL_PROP_WINDOW_CREATE_HIGH_PIXEL_DENSITY_BOOLEAN, true);
    SDL_Window* window = SDL_CreateWindowWithProperties(props);
    SDL_DestroyProperties(props);
    return window;
}

void set_handle(SDL_Window& window, const SDL_Rect& area, std::function<void()> on_press) {
    MenuPanel* panel = panel_of(window);
    panel.handle = NSMakeRect(area.x, area.y, area.w, area.h);
    panel.onHandlePress = ^{
      on_press();
    };
}

SurfacePtr create_picture(SDL_Point size) {
    const int pitch = size.x * SDL_BYTESPERPIXEL(SDL_PIXELFORMAT_ARGB8888);
    const std::size_t bytes = static_cast<std::size_t>(pitch) * static_cast<std::size_t>(size.y);
    // Memory from malloc would stay with the app after it is freed.
    void* pixels = mmap(nullptr, bytes, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANON, -1, 0);
    if (pixels == MAP_FAILED) {
        SDL_SetError("Not enough memory for a picture");
        return nullptr;
    }
    SurfacePtr picture(
        SDL_CreateSurfaceFrom(size.x, size.y, SDL_PIXELFORMAT_ARGB8888, pixels, pitch));
    if (!picture) {
        munmap(pixels, bytes);
        return nullptr;
    }
    // SDL calls this when the picture is freed, or right away if it fails here.
    const auto give_back = [](void* length, void* memory) {
        munmap(memory, reinterpret_cast<std::size_t>(length));
    };
    if (!SDL_SetPointerPropertyWithCleanup(SDL_GetSurfaceProperties(picture.get()), "mll.pixels",
                                           pixels, give_back, reinterpret_cast<void*>(bytes))) {
        return nullptr;
    }
    return picture;
}

void set_picture(SDL_Window& window, SurfacePtr picture) {
    @autoreleasepool {
        MenuPanel* panel = panel_of(window);
        const CFPtr<CGImageRef> image = make_image(std::move(picture));
        const CGFloat density = panel.backingScaleFactor;
        const CGSize size =
            CGSizeMake(static_cast<CGFloat>(CGImageGetWidth(image.get())) / density,
                       static_cast<CGFloat>(CGImageGetHeight(image.get())) / density);
        change_at_once([&] { show(panel.picture, (__bridge id)image.get(), size); });
    }
}

bool draw_backdrop(SDL_Window& window, SDL_Color color, SDL_Point size, int points_per_pixel,
                   const std::function<bool(SDL_Surface& picture)>& draw) {
    @autoreleasepool {
        MenuPanel* panel = panel_of(window);
        IOSurface* picture = free_picture(panel, size);
        if (picture == nil) {
            return SDL_SetError("No free picture for the backdrop");
        }
        if (!draw_in(picture, draw)) {
            return false;
        }
        const CFPtr<CGColorRef> fill(
            CGColorCreateSRGB(color.r / 255.0, color.g / 255.0, color.b / 255.0, color.a / 255.0));
        change_at_once([&] {
            panel.contentView.layer.backgroundColor = fill.get();
            show(panel.backdrop, picture,
                 CGSizeMake(size.x * points_per_pixel, size.y * points_per_pixel));
        });
        return true;
    }
}

void clear_pictures(SDL_Window& window) {
    @autoreleasepool {
        MenuPanel* panel = panel_of(window);
        change_at_once([&] {
            panel.picture.contents = nil;
            panel.backdrop.contents = nil;
            panel.backdropPictures = nil;
        });
        [CATransaction flush];  // Lets go of the pictures now, not at the next change.
    }
}

bool wants_less_motion() {
    return NSWorkspace.sharedWorkspace.accessibilityDisplayShouldReduceMotion;
}

}  // namespace mll::platform
