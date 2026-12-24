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

#include <mutex>

namespace bamboo::desktop {

namespace {

std::mutex g_backend_mutex;
std::vector<std::unique_ptr<DesktopBackend>> g_backends;
std::unique_ptr<DesktopBackend> g_test_backend;
bool g_backends_registered = false;

} // namespace

namespace detail {
void register_backend(std::unique_ptr<DesktopBackend> backend) {
    if (!backend) return;
    std::lock_guard<std::mutex> lock(g_backend_mutex);
    g_backends.push_back(std::move(backend));
}
} // namespace detail

void set_test_desktop_backend(std::unique_ptr<DesktopBackend> backend) {
    std::lock_guard<std::mutex> lock(g_backend_mutex);
    g_test_backend = std::move(backend);
}

#if !defined(_WIN32)
void prepare_process_identity(const AppIdentity&) {}
#endif

void ensure_platform_backends_registered() {
    {
        std::lock_guard<std::mutex> lock(g_backend_mutex);
        if (g_backends_registered) return;
        g_backends_registered = true;
    }
#if defined(__linux__)
    register_x11_backend();
    register_wayland_backend();
#elif defined(_WIN32)
    register_win32_backend();
#elif defined(__APPLE__)
    register_macos_backend();
#endif
}

const DesktopBackend* select_desktop_backend(const WindowHandle& window) {
    ensure_platform_backends_registered();
    std::lock_guard<std::mutex> lock(g_backend_mutex);
    if (g_test_backend) return g_test_backend.get();
    for (const auto& backend : g_backends) {
        if (backend && backend->matches(window)) return backend.get();
    }
    return nullptr;
}

BackendResult apply_window_identity(const AppIdentity& identity,
                                    const WindowHandle& window) {
    const DesktopBackend* backend = select_desktop_backend(window);
    if (!backend) {
        BackendResult result;
        result.ok = false;
        result.supported = false;
        result.backend = "none";
        result.detail = "no desktop backend matches this window";
        return result;
    }
    return backend->apply_identity(identity, window);
}

BackendResult apply_window_icon(const AppIcon& icon, const WindowHandle& window) {
    const DesktopBackend* backend = select_desktop_backend(window);
    if (!backend) {
        BackendResult result;
        result.ok = false;
        result.supported = false;
        result.backend = "none";
        result.detail = "no desktop backend matches this window";
        return result;
    }
    return backend->apply_icon(icon, window);
}

} // namespace bamboo::desktop
