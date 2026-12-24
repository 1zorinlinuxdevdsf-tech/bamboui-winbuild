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
#include <bamboo/core/hot.hpp>
#include <bamboo/core/hot_module.hpp>
#include <bamboo/ui/element.hpp>

#include <atomic>
#include <functional>
#include <memory>
#include <string>
#include <thread>

#include "build.hpp"
#include "module.hpp"
#include "repl.hpp"
#include "watch.hpp"

namespace bamboo {
class Ui;
}

namespace bamboo::hot {

enum class Key { None, Reload, Dismiss };

// Owns the reload loop: watch, rebuild, load, swap, retire.
//
// The window never sees a half-swapped app. A new generation only replaces the
// current one after it linked, passed the ABI check and was asked to build a
// frame; the old one stays mapped until a frame built from the new module was
// painted, and if the new view throws the old module is restored instead.
class Supervisor {
public:
    struct Hooks {
        // Runs before the old generation is retired. The host drops everything
        // that points into module code: frame callbacks, timers, hover ids.
        std::function<void()> detach{};
        std::function<void()> request_frame{};
    };

    Supervisor(const Config& config, Hooks hooks);
    ~Supervisor();
    Supervisor(const Supervisor&) = delete;
    Supervisor& operator=(const Supervisor&) = delete;

    [[nodiscard]] bool active() const { return m_current != nullptr; }

    // Builds one frame with the live module, the previous generation, or the
    // app's own builder — in that order. Never lets a bad module end the app.
    Element build(Ui& ui, const std::function<Element(Ui&)>& fallback);

    // Idle tick: detect edits and perform a swap when they settle. Returns true
    // when a new generation is on deck, so the host can re-read the window and
    // the theme the app asks for before building the frame.
    bool poll();

    // Window and theme of the live generation, or nullptr when the app does not
    // describe them. Owned by the module: copy before the next swap.
    [[nodiscard]] const WindowOptions* window() const {
        return m_current ? m_current->window() : nullptr;
    }
    [[nodiscard]] const Theme* theme() const {
        return m_current ? m_current->theme() : nullptr;
    }

    // Called once a frame built by the new module was painted.
    void commit();

    void rebuild_now();
    bool handle_key(Key key);

    [[nodiscard]] bool error_visible() const { return m_error; }
    void dismiss_error();

    // Host-built error panel. It uses core primitives only: components and the
    // view both live in the code that may be broken.
    Element error_view(Ui& ui);

    [[nodiscard]] Status status() const;
    [[nodiscard]] double poll_seconds() const { return m_config.poll_ms / 1000.0; }

private:
    // Compiling happens on a worker thread so the window keeps painting the
    // last good frame while the edit is being built. Only the cheap swap
    // (dlopen + symbol check) returns to the UI thread.
    void start_build();
    void apply_build();
    // The in-process path: no build system, no link, no swap of a module — the
    // compile and the pointer store happen on this thread, inside one poll.
    void reload_in_process();
    void fail(std::string text);
    std::string stage_path();

    Config m_config;
    Hooks m_hooks;
    std::unique_ptr<Watcher> m_watcher;
    std::unique_ptr<Module> m_current;
    std::unique_ptr<Module> m_previous;
    std::string m_error_text{};
    bool m_error = false;
    bool m_installed = false;
    bool m_pending_commit = false;
    std::thread m_worker;
    // The interpreter session is opened and filled once, in the background, so
    // the window paints while the headers are being parsed.
    std::unique_ptr<ReplEngine> m_repl;
    std::thread m_warm;
    std::atomic<bool> m_repl_ready{false};
    std::atomic<bool> m_busy{false};
    std::atomic<bool> m_result_ready{false};
    std::atomic<bool> m_stale{false};
    BuildResult m_result{};
    int m_generation = 0;
    int m_staged = 0;
    // Where the last reload spent its time, phase by phase.
    double m_edit_ms = 0.0; // when the edit that is building was noticed
    double m_detect_ms = 0.0;
    double m_compile_ms = 0.0;
    double m_link_ms = 0.0;
    double m_swap_ms = 0.0;
    double m_total_ms = 0.0;
    int m_units = 0;
    int m_chunks = 0;
    double m_last_build_ms = 0.0;
    double m_last_swap_ms = 0.0;
};

} // namespace bamboo::hot
