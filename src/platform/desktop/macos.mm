// Copyright 2026 BamboUI Contributors
//
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
//
//     http://www.apache.org/licenses/LICENSE-2.0
//
// Unless required by applicable law or agreed to in writing, software
// distributed under the License is distributed on an "AS IS" BASIS,
// WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
// See the License for the specific language governing permissions and
// limitations under the License.
//
// SPDX-License-Identifier: Apache-2.0

#include <bamboo/platform/desktop/Backend.hpp>

#include "backend_registry.hpp"

#if defined(__APPLE__)

#import <Cocoa/Cocoa.h>
#include <algorithm>
#include <cstdint>
#include <vector>

namespace bamboo::desktop {
namespace {

class MacosBackend final : public DesktopBackend {
public:
    std::string_view name() const override { return "macos"; }

    bool matches(const WindowHandle& window) const override {
        return window.cocoa_window != nullptr || window.glfw_window != nullptr;
    }

    BackendResult apply_identity(const AppIdentity& identity,
                                 const WindowHandle& window) const override {
        (void)identity;
        BackendResult result;
        result.backend = "macos";
        if (!matches(window)) {
            result.ok = false;
            result.supported = false;
            result.detail = "no Cocoa window handle";
            return result;
        }
        result.ok = true;
        result.supported = true;
        result.detail = "macOS app identity is supplied by the bundle Info.plist";
        return result;
    }

    BackendResult apply_icon(const AppIcon& icon,
                             const WindowHandle& window) const override {
        BackendResult result;
        result.backend = "macos";
        if (!matches(window)) {
            result.ok = false;
            result.supported = false;
            result.detail = "no Cocoa window handle";
            return result;
        }
        const IconBitmap* best = nullptr;
        for (const auto& bitmap : icon.bitmaps) {
            if (!bitmap.valid()) continue;
            if (!best || bitmap.width > best->width) best = &bitmap;
        }
        if (!best) {
            result.ok = false;
            result.supported = true;
            result.detail = "no valid icon bitmap";
            return result;
        }
        @autoreleasepool {
            std::vector<std::uint8_t> pixels = best->rgba;
            CGColorSpaceRef space = CGColorSpaceCreateDeviceRGB();
            CFDataRef data = CFDataCreate(kCFAllocatorDefault, pixels.data(),
                                          static_cast<CFIndex>(pixels.size()));
            CGDataProviderRef provider = data ? CGDataProviderCreateWithCFData(data) : nullptr;
            if (data) CFRelease(data);
            CGImageRef image = (provider != nullptr) ? CGImageCreate(
                std::size_t(best->width), std::size_t(best->height), 8, 32,
                std::size_t(best->width) * 4u, space,
                kCGImageAlphaLast | kCGBitmapByteOrder32Big, provider, nullptr, false,
                kCGRenderingIntentDefault) : nullptr;
            if (image) {
                NSImage* ns_image = [[NSImage alloc]
                    initWithCGImage:image
                               size:NSMakeSize(best->width, best->height)];
                [image release];
                NSApplication* app = NSApp ? NSApp : [NSApplication sharedApplication];
                if (app && ns_image) {
                    [app setApplicationIconImage:ns_image];
                    result.ok = true;
                    result.supported = true;
                    result.detail = "NSApp setApplicationIconImage set";
                } else {
                    result.ok = false;
                    result.supported = false;
                    result.detail = "NSApplication unavailable";
                }
                [ns_image release];
            } else {
                result.ok = false;
                result.supported = true;
                result.detail = "CGImageCreate failed";
            }
            if (provider) CGDataProviderRelease(provider);
            CGColorSpaceRelease(space);
        }
        return result;
    }
};

} // namespace

void register_macos_backend() {
    detail::register_backend(std::make_unique<MacosBackend>());
}

} // namespace bamboo::desktop

#endif
