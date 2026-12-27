#import <Foundation/Foundation.h>

#include <utility>

#include "platform/download.hpp"
#include "platform/macos/strings.hpp"

namespace mll::platform {
namespace {

constexpr NSTimeInterval kTimeout = 15;
constexpr NSInteger kStatusOk = 200;
constexpr NSUInteger kMaxBytes = 1 << 20;

std::optional<std::string> read_text(NSData* data, NSURLResponse* response) {
    const bool is_http = [response isKindOfClass:NSHTTPURLResponse.class];
    if (!data || data.length > kMaxBytes || !is_http ||
        static_cast<NSHTTPURLResponse*>(response).statusCode != kStatusOk) {
        return std::nullopt;
    }
    return std::string(static_cast<const char*>(data.bytes), data.length);
}

}  // namespace

void download(const std::string& address,
              std::function<void(std::optional<std::string> text)> on_done) {
    @autoreleasepool {
        // "Ephemeral" keeps no cookies and writes nothing to the disk.
        NSURLSessionConfiguration* settings =
            NSURLSessionConfiguration.ephemeralSessionConfiguration;
        settings.timeoutIntervalForResource = kTimeout;
        settings.HTTPAdditionalHeaders = @{@"User-Agent" : @"Mozilla/5.0"};
        NSURLSession* session = [NSURLSession sessionWithConfiguration:settings];

        const auto finish = [on_done = std::move(on_done)](NSData* data, NSURLResponse* response) {
            on_done(read_text(data, response));
        };
        [[session dataTaskWithURL:[NSURL URLWithString:to_ns(address)]
                completionHandler:^(NSData* data, NSURLResponse* response, NSError*) {
                  dispatch_async(dispatch_get_main_queue(), ^{
                    finish(data, response);
                  });
                }] resume];
        [session finishTasksAndInvalidate];
    }
}

}  // namespace mll::platform
