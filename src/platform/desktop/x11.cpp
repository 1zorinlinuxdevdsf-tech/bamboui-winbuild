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

#if defined(__linux__)

#include <X11/Xlib.h>

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <dlfcn.h>
#include <string>
#include <vector>

namespace bamboo::desktop {
namespace {

// Named X11 protocol constants (no magic numbers in logic).
constexpr unsigned long kXaString = 31;   // XA_STRING
constexpr unsigned long kXaCardinal = 6;  // XA_CARDINAL
constexpr int kPropModeReplace = 0;       // PropModeReplace

struct XlibApi {
    using InternAtomFn = Atom (*)(Display*, const char*, int);
    using ChangePropertyFn = int (*)(Display*, Window, Atom, Atom, int, int,
                                     const unsigned char*, int);
    using DeletePropertyFn = int (*)(Display*, Window, Atom);
    using FlushFn = int (*)(Display*);

    InternAtomFn intern_atom = nullptr;
    ChangePropertyFn change_property = nullptr;
    DeletePropertyFn delete_property = nullptr;
    FlushFn flush = nullptr;
    bool available = false;
};

const XlibApi& xlib_api() {
    static const XlibApi api = [] {
        XlibApi out;
        void* handle = dlopen("libX11.so.6", RTLD_NOW | RTLD_GLOBAL);
        if (!handle) handle = dlopen("libX11.so", RTLD_NOW | RTLD_GLOBAL);
        if (!handle) return out;
        out.intern_atom = reinterpret_cast<XlibApi::InternAtomFn>(
            dlsym(handle, "XInternAtom"));
        out.change_property = reinterpret_cast<XlibApi::ChangePropertyFn>(
            dlsym(handle, "XChangeProperty"));
        out.delete_property = reinterpret_cast<XlibApi::DeletePropertyFn>(
            dlsym(handle, "XDeleteProperty"));
        out.flush = reinterpret_cast<XlibApi::FlushFn>(dlsym(handle, "XFlush"));
        out.available = out.intern_atom && out.change_property && out.flush;
        return out;
    }();
    return api;
}

void set_utf8_property(const XlibApi& api, Display* display, Window window,
                       const char* name, const std::string& value) {
    const Atom prop = api.intern_atom(display, name, 0);
    const Atom utf8 = api.intern_atom(display, "UTF8_STRING", 0);
    if (!prop || !utf8) return;
    api.change_property(display, window, prop, utf8, 8, kPropModeReplace,
                        reinterpret_cast<const unsigned char*>(value.data()),
                        int(value.size()));
}

class X11Backend final : public DesktopBackend {
public:
    std::string_view name() const override { return "x11"; }

    bool matches(const WindowHandle& window) const override {
        return !window.wayland && window.x11_window != 0 && window.x11_display != nullptr;
    }

    BackendResult apply_identity(const AppIdentity& identity,
                                 const WindowHandle& window) const override {
        BackendResult result;
        result.backend = "x11";
        if (!matches(window)) {
            result.ok = false;
            result.supported = false;
            result.detail = "no X11 window/display handle";
            return result;
        }
        const XlibApi& api = xlib_api();
        if (!api.available) {
            result.ok = false;
            result.supported = false;
            result.detail = "libX11 unavailable for dynamic symbols";
            return result;
        }
        Display* display = static_cast<Display*>(window.x11_display);
        const Window xwindow = static_cast<Window>(window.x11_window);
        const WindowIdentityHints hints = window_identity_hints(identity);

        // WM_CLASS: NUL-terminated "instance\0class\0". GLFW already applies the
        // hints before mapping; writing the property again keeps direct X11
        // hosts (or an older GLFW) on the same identity.
        {
            std::string wm_class = hints.x11_instance_name;
            wm_class.push_back('\0');
            wm_class += hints.x11_class_name;
            wm_class.push_back('\0');
            const Atom wm_class_atom = api.intern_atom(display, "WM_CLASS", 0);
            if (wm_class_atom) {
                api.change_property(display, xwindow, wm_class_atom, kXaString, 8,
                                    kPropModeReplace,
                                    reinterpret_cast<const unsigned char*>(wm_class.data()),
                                    int(wm_class.size()));
            }
        }
        set_utf8_property(api, display, xwindow, "_GTK_APPLICATION_ID", identity.app_id);
        set_utf8_property(api, display, xwindow, "_KDE_NET_WM_DESKTOP_FILE",
                          hints.desktop_file);
        api.flush(display);
        result.ok = true;
        result.supported = true;
        result.detail = "WM_CLASS, _GTK_APPLICATION_ID and _KDE_NET_WM_DESKTOP_FILE set";
        return result;
    }

    BackendResult apply_icon(const AppIcon& icon,
                             const WindowHandle& window) const override {
        BackendResult result;
        result.backend = "x11";
        if (!matches(window)) {
            result.ok = false;
            result.supported = false;
            result.detail = "no X11 window/display handle";
            return result;
        }
        const XlibApi& api = xlib_api();
        if (!api.available) {
            result.ok = false;
            result.supported = false;
            result.detail = "libX11 unavailable for dynamic symbols";
            return result;
        }
        Display* display = static_cast<Display*>(window.x11_display);
        const Window xwindow = static_cast<Window>(window.x11_window);
        const Atom net_wm_icon = api.intern_atom(display, "_NET_WM_ICON", 0);
        if (!net_wm_icon) {
            result.ok = false;
            result.supported = false;
            result.detail = "cannot intern _NET_WM_ICON";
            return result;
        }
        std::vector<const IconBitmap*> bitmaps;
        for (const auto& bitmap : icon.bitmaps) {
            if (bitmap.valid()) bitmaps.push_back(&bitmap);
        }
        if (bitmaps.empty()) {
            if (!icon.bitmaps.empty()) {
                result.ok = false;
                result.supported = true;
                result.detail = "no valid icon bitmaps";
                return result;
            }
            if (api.delete_property) {
                api.delete_property(display, xwindow, net_wm_icon);
                api.flush(display);
            }
            result.ok = true;
            result.supported = true;
            result.detail = "cleared _NET_WM_ICON";
            return result;
        }
        std::sort(bitmaps.begin(), bitmaps.end(),
                  [](const IconBitmap* a, const IconBitmap* b) {
                      return a->width < b->width;
                  });
        std::size_t long_count = 0;
        for (const IconBitmap* bitmap : bitmaps) {
            long_count += 2u + std::size_t(bitmap->width) * std::size_t(bitmap->height);
        }
        std::vector<unsigned long> data;
        data.reserve(long_count);
        for (const IconBitmap* bitmap : bitmaps) {
            data.push_back(static_cast<unsigned long>(bitmap->width));
            data.push_back(static_cast<unsigned long>(bitmap->height));
            const std::size_t pixels = std::size_t(bitmap->width) * std::size_t(bitmap->height);
            for (std::size_t i = 0; i < pixels; ++i) {
                const std::uint8_t* px = bitmap->rgba.data() + i * 4u;
                const unsigned long argb =
                    (static_cast<unsigned long>(px[0]) << 16) |
                    (static_cast<unsigned long>(px[1]) << 8) |
                    static_cast<unsigned long>(px[2]) |
                    (static_cast<unsigned long>(px[3]) << 24);
                data.push_back(argb);
            }
        }
        // XChangeProperty format 32 expects an array of longs (Xlib packs the
        // low 32 bits), matching GLFW's _glfwSetWindowIconX11 implementation.
        api.change_property(display, xwindow, net_wm_icon, kXaCardinal, 32,
                            kPropModeReplace,
                            reinterpret_cast<const unsigned char*>(data.data()),
                            int(data.size()));
        api.flush(display);
        result.ok = true;
        result.supported = true;
        result.detail = "multi-scale _NET_WM_ICON set (" + std::to_string(bitmaps.size()) +
                        " sizes)";
        return result;
    }
};

} // namespace

void register_x11_backend() {
    detail::register_backend(std::make_unique<X11Backend>());
}

} // namespace bamboo::desktop

#endif
