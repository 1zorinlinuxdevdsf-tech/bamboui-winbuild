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

#include <bamboo/ime/ImeConfig.hpp>
#include <bamboo/ime/ImeTypes.hpp>

#include <functional>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace bamboo::ime {

// Contract every IME backend implements. Backends own platform protocol state
// and expose a non-blocking poll() that drains queued events; all methods are
// called on the UI thread except the backend's own internal worker, which must
// only enqueue into its mutex-protected queue and call the wake callback.
class ImeBackend {
public:
    using WakeCallback = std::function<void()>;

    virtual ~ImeBackend() = default;

    // Stable id used by config/registry ("ibus", "xim", "fake", "none", ...).
    [[nodiscard]] virtual std::string_view name() const = 0;

    // True when the platform, integration library and runtime prerequisites
    // (e.g. a discoverable IBus bus address) are present. Does not start.
    [[nodiscard]] virtual bool available() const = 0;

    // Starts the backend. Errors leave the backend stopped and set `error`.
    virtual bool start(const ImeConfig& config, const ImeHostContext& host,
                       std::string* error) = 0;
    virtual void stop() = 0;
    [[nodiscard]] virtual bool started() const = 0;
    [[nodiscard]] virtual ImeBackendState state() const = 0;
    [[nodiscard]] virtual ImeCapabilities capabilities() const = 0;

    virtual void focus_in() = 0;
    virtual void focus_out() = 0;
    virtual void reset() = 0;

    // Returns true when the backend consumed the key (the host must not insert
    // raw text or run shortcuts for it). False = normal host handling.
    virtual bool process_key_event(const ImeKeyEvent& event) = 0;

    virtual void set_cursor_rect(const ImeRect& rect) = 0;
    virtual void set_surrounding_text(const ImeSurroundingText& text) = 0;
    virtual void set_capabilities(const ImeCapabilities& capabilities) = 0;

    // Drains queued events into `out` (append) without blocking.
    virtual void poll(std::vector<ImeEvent>& out) = 0;

    // Optional host wake-up hook (e.g. glfwPostEmptyEvent) invoked when the
    // backend enqueues an event from its internal worker thread.
    virtual void set_wake_callback(WakeCallback callback) { (void)callback; }
};

using ImeBackendFactory = std::function<std::unique_ptr<ImeBackend>(const ImeConfig&)>;

// Data-driven backend registry. Built-ins register themselves on first use;
// adding a backend only registers a name -> factory pair here.
class ImeBackendRegistry {
public:
    static void register_backend(std::string name, ImeBackendFactory factory);

    // Creates a backend instance by id. "none" and "auto" are special:
    // "none" returns the no-op backend; "auto" resolves through resolve().
    // Returns nullptr with `error` when unavailable/unknown.
    static std::unique_ptr<ImeBackend> create(const std::string& id,
                                              const ImeConfig& config,
                                              std::string* error = nullptr);

    // Selects the backend for `config`: explicit id (with fallback to
    // auto_order then "none" when unavailable, reported through `error` as a
    // warning) or the first available entry of auto_order. `used_fallback`
    // reports whether the requested backend was not used.
    static std::unique_ptr<ImeBackend> resolve(const ImeConfig& config,
                                               std::string* error = nullptr,
                                               bool* used_fallback = nullptr);

    [[nodiscard]] static bool is_registered(std::string_view id);
    [[nodiscard]] static bool available(std::string_view id);
    [[nodiscard]] static std::vector<std::string> names();
};

// Factory hooks implemented by platform translation units. The registry's
// built-in registration calls the ones available on this build.
std::unique_ptr<ImeBackend> make_none_backend();
std::unique_ptr<ImeBackend> make_fake_backend(const ImeConfig& config);
std::unique_ptr<ImeBackend> make_ibus_backend();
std::unique_ptr<ImeBackend> make_xim_backend();

#if defined(_WIN32)
std::unique_ptr<ImeBackend> make_windows_backend();
#endif
#if defined(__APPLE__)
std::unique_ptr<ImeBackend> make_macos_backend();
#endif

} // namespace bamboo::ime
