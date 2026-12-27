#import <AppKit/AppKit.h>

#include <SDL3/SDL.h>

#include <set>
#include <system_error>

#include "platform/apps.hpp"
#include "platform/macos/strings.hpp"

namespace mll::platform {
namespace {

namespace fs = std::filesystem;

constexpr const char* kFinder = "/System/Library/CoreServices/Finder.app";

std::string without_app_suffix(const std::string& name) {
    constexpr std::string_view kSuffix = ".app";
    return name.ends_with(kSuffix) ? name.substr(0, name.size() - kSuffix.size()) : name;
}

Findable make_app(const fs::path& app) {
    const std::string file_name = app.stem().string();
    // The name in the user's language, as Finder shows it.
    const std::string name = without_app_suffix(
        to_utf8([NSFileManager.defaultManager displayNameAtPath:to_ns(app.string())]));
    const std::string folder =
        to_utf8([to_ns(app.parent_path().string()) stringByAbbreviatingWithTildeInPath]);
    return {.result = {.title = name.empty() ? file_name : name,
                       .detail = folder,
                       .action = Result::Action::kOpen,
                       .value = app.string()},
            .other_name = name == file_name ? "" : file_name};
}

/// What is directly in a folder.
std::vector<fs::directory_entry> entries_of(const fs::path& folder) {
    std::vector<fs::directory_entry> entries;
    std::error_code error;
    for (fs::directory_iterator it(folder, error), end; !error && it != end; it.increment(error)) {
        entries.push_back(*it);
    }
    return entries;
}

bool is_app(const fs::path& path) { return path.extension() == ".app"; }

/// "" for a program that is not an app.
std::string path_of(NSRunningApplication* app) {
    return [app.bundleURL.pathExtension isEqualToString:@"app"] ? to_utf8(app.bundleURL.path) : "";
}

}  // namespace

std::vector<fs::path> app_folders() {
    std::vector<fs::path> folders = {
        "/Applications", "/System/Applications", "/System/Library/CoreServices/Applications",
        to_utf8([NSHomeDirectory() stringByAppendingPathComponent:@"Applications"])};
    const std::vector<fs::path> top_folders = folders;
    for (const fs::path& top : top_folders) {
        for (const fs::directory_entry& entry : entries_of(top)) {
            std::error_code ignored;
            if (!is_app(entry.path()) && entry.is_directory(ignored) &&
                !entry.is_symlink(ignored)) {
                folders.push_back(entry.path());
            }
        }
    }
    return folders;
}

std::vector<Findable> installed_apps() {
    std::set<fs::path> paths = {kFinder};
    for (const fs::path& folder : app_folders()) {
        for (const fs::directory_entry& entry : entries_of(folder)) {
            if (is_app(entry.path())) {
                paths.insert(entry.path());
            }
        }
    }

    std::vector<Findable> apps;
    apps.reserve(paths.size());
    for (const fs::path& path : paths) {
        @autoreleasepool {
            apps.push_back(make_app(path));
        }
    }
    return apps;
}

std::vector<std::string> open_apps() {
    @autoreleasepool {
        NSArray<NSRunningApplication*>* apps = [NSWorkspace.sharedWorkspace.runningApplications
            sortedArrayUsingDescriptors:@[ [NSSortDescriptor sortDescriptorWithKey:@"launchDate"
                                                                         ascending:NO] ]];
        std::vector<std::string> paths;
        for (NSRunningApplication* app in apps) {
            if (app.activationPolicy == NSApplicationActivationPolicyRegular) {
                paths.push_back(path_of(app));
            }
        }
        return paths;
    }
}

std::string app_in_front() {
    @autoreleasepool {
        return path_of(NSWorkspace.sharedWorkspace.frontmostApplication);
    }
}

void watch_used_apps(std::function<void(const std::string& path)> on_use) {
    [NSWorkspace.sharedWorkspace.notificationCenter
        addObserverForName:NSWorkspaceDidActivateApplicationNotification
                    object:nil
                     queue:NSOperationQueue.mainQueue
                usingBlock:^(NSNotification* news) {
                  on_use(path_of(news.userInfo[NSWorkspaceApplicationKey]));
                }];
}

void open(const std::string& path) {
    @autoreleasepool {
        NSURL* url = [NSURL fileURLWithPath:to_ns(path)];
        [NSWorkspace.sharedWorkspace openURL:url
                               configuration:[NSWorkspaceOpenConfiguration configuration]
                           completionHandler:^(NSRunningApplication*, NSError* error) {
                             if (error) {
                                 SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "Could not open it: %s",
                                              error.localizedDescription.UTF8String);
                             }
                           }];
    }
}

void show_in_folder(const std::string& path) {
    @autoreleasepool {
        [NSWorkspace.sharedWorkspace
            activateFileViewerSelectingURLs:@[ [NSURL fileURLWithPath:to_ns(path)] ]];
    }
}

fs::path ui_font() { return "/System/Library/Fonts/SFNS.ttf"; }

}  // namespace mll::platform
