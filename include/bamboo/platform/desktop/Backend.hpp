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

#pragma once
// Platform window-identity backends. Each backend owns one platform mechanism:
// X11 (WM_CLASS hints + _GTK_APPLICATION_ID/_KDE_NET_WM_DESKTOP_FILE/_NET_WM_ICON),
// Wayland (GLFW app_id hint + xdg_toplevel_icon_v1 preparation), Win32
// (AppUserModelID + WM_SETICON), macOS (Dock tile application icon).

#include <bamboo/platform/desktop/AppIdentity.hpp>

#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace bamboo::desktop {

struct WindowHandle {
    void* glfw_window = nullptr;
    bool wayland = false;
    std::uint64_t x11_window = 0;
    void* x11_display = nullptr;
    void* wayland_display = nullptr;
    void* wayland_surface = nullptr;
    void* win32_hwnd = nullptr;
    void* cocoa_window = nullptr;
};

struct BackendResult {
    bool ok = true;
    bool supported = true;
    std::string backend;
    std::string detail;
};

class DesktopBackend {
public:
    virtual ~DesktopBackend() = default;
    [[nodiscard]] virtual std::string_view name() const = 0;
    [[nodiscard]] virtual bool matches(const WindowHandle& window) const = 0;
    virtual BackendResult apply_identity(const AppIdentity& identity,
                                         const WindowHandle& window) const = 0;
    virtual BackendResult apply_icon(const AppIcon& icon,
                                     const WindowHandle& window) const = 0;
};

// Backend registry (built-ins registered once by the platform TU).
[[nodiscard]] const DesktopBackend* select_desktop_backend(const WindowHandle& window);
[[nodiscard]] BackendResult apply_window_identity(const AppIdentity& identity,
                                                  const WindowHandle& window);
[[nodiscard]] BackendResult apply_window_icon(const AppIcon& icon,
                                              const WindowHandle& window);

// Called before the native window exists (Win32 AppUserModelID must be set
// before any window; no-op on other platforms).
void prepare_process_identity(const AppIdentity& identity);

// Backend registration hooks implemented in platform-specific TUs.
void register_x11_backend();
void register_wayland_backend();
void register_win32_backend();
void register_macos_backend();
void ensure_platform_backends_registered();

// Test seam: register a fake backend (nullptr clears the test override).
void set_test_desktop_backend(std::unique_ptr<DesktopBackend> backend);

} // namespace bamboo::desktop
