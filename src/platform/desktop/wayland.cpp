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

#include <string>

namespace bamboo::desktop {
namespace {

// Wayland identity is driven by GLFW_WAYLAND_APP_ID (set before window
// creation): the compositor matches xdg_toplevel.set_app_id against
// <app_id>.desktop and the installed hicolor icon. The optional staging
// xdg_toplevel_icon_v1 protocol needs the xdg_toplevel object, which GLFW 3.4
// does not expose (glfwGetWaylandWindow returns wl_surface only). The module
// keeps the surface handle and reports this limit honestly instead of
// pretending a window icon was installed.
class WaylandBackend final : public DesktopBackend {
public:
    std::string_view name() const override { return "wayland"; }

    bool matches(const WindowHandle& window) const override {
        return window.wayland && window.wayland_display != nullptr &&
               window.wayland_surface != nullptr;
    }

    BackendResult apply_identity(const AppIdentity& identity,
                                 const WindowHandle& window) const override {
        BackendResult result;
        result.backend = "wayland";
        if (!matches(window)) {
            result.ok = false;
            result.supported = false;
            result.detail = "no Wayland surface/display handle";
            return result;
        }
        if (identity.app_id.empty()) {
            result.ok = false;
            result.supported = false;
            result.detail = "empty app_id";
            return result;
        }
        result.ok = true;
        result.supported = true;
        result.detail = "app_id=" + identity.app_id +
                        " set at creation via GLFW_WAYLAND_APP_ID; desktop file " +
                        desktop_file_name(identity.app_id);
        return result;
    }

    BackendResult apply_icon(const AppIcon& icon,
                             const WindowHandle& window) const override {
        (void)icon;
        BackendResult result;
        result.backend = "wayland";
        if (!matches(window)) {
            result.ok = false;
            result.supported = false;
            result.detail = "no Wayland surface/display handle";
            return result;
        }
        result.ok = false;
        result.supported = false;
        result.detail =
            "xdg_toplevel_icon_v1 not applied: GLFW 3.4 exposes wl_surface but not "
            "the xdg_toplevel proxy required by the protocol; install the .desktop "
            "and hicolor icons so the compositor resolves the icon by app_id";
        return result;
    }
};

} // namespace

void register_wayland_backend() {
    detail::register_backend(std::make_unique<WaylandBackend>());
}

} // namespace bamboo::desktop

#endif
