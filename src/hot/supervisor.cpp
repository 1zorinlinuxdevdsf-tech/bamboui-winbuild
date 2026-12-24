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

#include "supervisor.hpp"

#include <bamboo/core/app.hpp>
#include <bamboo/core/log.hpp>
#include <bamboo/ui/style.hpp>
#include <bamboo/ui/theme.hpp>

#include "build.hpp"

#include <algorithm>
#include <chrono>
#include <filesystem>
#include <system_error>
#include <utility>
#include <vector>

namespace bamboo::hot {
namespace {

double now_ms() {
    return std::chrono::duration<double, std::milli>(
               std::chrono::steady_clock::now().time_since_epoch())
        .count();
}

// Last lines of a build log, so the panel always shows the error itself.
std::string tail(const std::string& log, size_t max_lines = 18) {
    std::vector<size_t> breaks;
    for (size_t i = 0; i < log.size(); ++i) {
        if (log[i] == '\n') breaks.push_back(i);
    }
    if (breaks.size() <= max_lines) return log;
    const size_t start = breaks[breaks.size() - max_lines - 1] + 1;
    return log.substr(start);
}

std::string trim(std::string value) {
    while (!value.empty() && (value.back() == '\n' || value.back() == '\r' ||
                              value.back() == ' ')) {
        value.pop_back();
    }
    return value;
}

} // namespace

Supervisor::Supervisor(const Config& config, Hooks hooks)
    : m_config(config), m_hooks(std::move(hooks)) {
    if (!m_config.watch.empty()) {
        m_watcher = std::make_unique<Watcher>(m_config.watch, m_config.debounce_ms);
        // The kernel reports edits, so a reload should not wait for the slow
        // idle tick meant for trees that have to be rescanned.
        if (m_watcher->event_based() && m_config.poll_ms > 16.0) {
            m_config.poll_ms = 16.0;
        }
        BAMBOO_INFO("hot: %zu carpeta(s) vigiladas %s", m_config.watch.size(),
                    m_watcher->event_based() ? "por eventos (inotify)"
                                             : "por sondeo de mtime");
    }

    // In-process compiler: the app is parsed into a live session and its entry
    // points are published, so a save becomes a re-parse of the declarations
    // that changed instead of a compiler run, a link and a dlopen. The only
    // expensive step — the framework headers — happens here, in the background,
    // while the window paints.
    if (m_config.engine == "repl" && ReplEngine::available()) {
        m_repl = std::make_unique<ReplEngine>();
        m_warm = std::thread([this] {
            if (!m_repl) return;
            std::string error;
            if (!m_repl->open(m_config, &error)) {
                BAMBOO_ERROR("hot: sin compilador en proceso (%s); se usa el build system",
                             error.c_str());
                return;
            }
            const ReloadResult loaded = m_repl->load();
            if (!loaded.ok) {
                BAMBOO_ERROR("hot: la app no compila en proceso (%s); se usa el build system",
                             loaded.error.c_str());
                return;
            }
            m_repl_ready = true;
            BAMBOO_INFO("hot: app compilada en proceso · %d trozo(s) en %d archivo(s)",
                        loaded.chunks, loaded.files);
        });
    }

    // A module that is already on disk (a previous session, or a build that
    // ran before the app started) is loaded before the first frame, so startup
    // and reload take the same path.
    std::string error;
    if (auto module = Module::load(m_config.module_path, &error)) {
        m_current = std::move(module);
        m_generation = 1;
    } else if (!error.empty()) {
        // No module yet: say why instead of showing an empty window.
        m_error = true;
        m_error_text = error;
    }
}

Supervisor::~Supervisor() {
    if (m_warm.joinable()) m_warm.join();
    if (m_worker.joinable()) m_worker.join();
    if (m_hooks.detach) m_hooks.detach();
    m_previous.reset();
    m_current.reset();
}

Element Supervisor::build(Ui& ui, const std::function<Element(Ui&)>& fallback) {
    if (m_current) {
        // Components shipped with the core are installed by the host; a module
        // may add its own through the same contract, exactly once.
        if (!m_installed) {
            m_current->install(ui.components());
            m_installed = true;
        }
        try {
            return m_current->build(ui);
        } catch (const std::exception& error) {
            fail(std::string("view threw: ") + error.what());
        } catch (...) {
            fail("view threw");
        }
        // The generation that just failed is not usable; go back to the one
        // that produced the last painted frame.
        m_current.reset();
        if (m_previous) {
            m_current = std::move(m_previous);
            try {
                return m_current->build(ui);
            } catch (...) {
                m_current.reset();
            }
        }
    }

    if (m_previous) {
        try {
            return m_previous->build(ui);
        } catch (...) {
            m_previous.reset();
        }
    }
    return fallback(ui);
}

bool Supervisor::poll() {
    // Keep watching while a build runs: a second save must never be lost.
    if (m_watcher && m_watcher->poll()) {
        if (m_busy) {
            m_stale = true;
        } else {
            start_build();
        }
    }
    if (!m_result_ready.exchange(false)) return false;
    apply_build();
    return m_pending_commit;
}

void Supervisor::rebuild_now() {
    if (!m_busy) start_build();
}

bool Supervisor::handle_key(Key key) {
    switch (key) {
        case Key::Reload:
            rebuild_now();
            return true;
        case Key::Dismiss:
            if (!m_error) return false;
            dismiss_error();
            return true;
        case Key::None: break;
    }
    return false;
}

void Supervisor::dismiss_error() {
    m_error = false;
    m_error_text.clear();
    if (m_hooks.request_frame) m_hooks.request_frame();
}

void Supervisor::start_build() {
    if (m_busy) return;
    // A session that is still warming up is worth waiting for: the first save
    // after startup must not fall back to a full build.
    if (m_warm.joinable()) m_warm.join();
    if (m_repl && m_repl_ready) {
        reload_in_process();
        return;
    }
    if (m_config.build_dir.empty() || m_config.build_target.empty()) {
        fail("no build target configured for this app");
        return;
    }
    if (m_worker.joinable()) m_worker.join();

    m_busy = true;
    m_stale = false;

    // Latency is measured from the edit, not from the build: waiting for the
    // quiet period is part of what the user feels.
    const double started = now_ms();
    m_edit_ms = m_watcher ? m_watcher->last_change_ms() : 0.0;
    if (m_edit_ms <= 0.0 || m_edit_ms > started) m_edit_ms = started;
    m_detect_ms = started - m_edit_ms;

    const std::string build_dir = m_config.build_dir;
    const std::string target = m_config.build_target;
    const std::string tool = m_config.build_tool;
    m_worker = std::thread([this, build_dir, target, tool] {
        m_result = run_build(build_dir, target, tool);
        m_result_ready = true;
        m_busy = false;
    });
}

void Supervisor::apply_build() {
    if (m_worker.joinable()) m_worker.join();
    const BuildResult& result = m_result;
    const double started = now_ms();
    m_last_build_ms = result.ms;
    m_compile_ms = result.compile_ms;
    m_link_ms = result.link_ms;
    m_units = result.units;
    m_chunks = 0;

    if (!result.ok) {
        fail("build failed (exit " + std::to_string(result.exit_code) + ")\n" +
             tail(trim(result.log)));
        return;
    }

    // Each generation gets its own file: the previous one is still mapped, and
    // overwriting a mapped object is how a reload turns into a crash.
    const std::string staged = stage_path();
    std::error_code copy_error;
    std::filesystem::create_directories(m_config.stage_dir, copy_error);
    std::filesystem::copy_file(m_config.module_path, staged,
                               std::filesystem::copy_options::overwrite_existing,
                               copy_error);
    if (copy_error) {
        fail("cannot stage module: " + copy_error.message());
        return;
    }

    std::string error;
    auto module = Module::load(staged, &error);
    if (!module) {
        std::filesystem::remove(staged, copy_error);
        fail(error.empty() ? "module rejected" : error);
        return;
    }

    // Everything the host owns and points into module code is dropped before
    // the old generation is let go.
    if (m_hooks.detach) m_hooks.detach();

    m_previous = std::move(m_current);
    m_current = std::move(module);
    m_installed = false;
    m_pending_commit = true;
    m_error = false;
    m_error_text.clear();
    ++m_generation;
    m_swap_ms = now_ms() - started;
    m_last_swap_ms = m_swap_ms;
    m_total_ms = now_ms() - m_edit_ms;

    // One line that says where a save went. Phase timings come from the build
    // system's own log, so they are measured, not estimated.
    BAMBOO_INFO("hot: gen %d · %.0f ms (espera %.0f · compilar %.0f · enlazar %.0f · swap %.1f · %d unidad(es))",
                m_generation, m_total_ms, m_detect_ms, m_compile_ms, m_link_ms,
                m_swap_ms, m_units);
    if (m_hooks.request_frame) m_hooks.request_frame();
}

void Supervisor::reload_in_process() {
    m_busy = true;
    m_stale = false;

    const double started = now_ms();
    m_edit_ms = m_watcher ? m_watcher->last_change_ms() : 0.0;
    if (m_edit_ms <= 0.0 || m_edit_ms > started) m_edit_ms = started;
    m_detect_ms = started - m_edit_ms;

    // The declarations that are about to be replaced sit under everything the
    // host may hold: frame callbacks, timers, hover ids. Drop them first, not
    // after the code is gone.
    if (m_hooks.detach) m_hooks.detach();

    const ReloadResult result = m_repl->reload();
    m_busy = false;
    m_last_build_ms = now_ms() - started;
    m_compile_ms = result.parse_ms + result.codegen_ms;
    m_link_ms = 0.0;
    m_units = result.files;
    m_chunks = result.chunks;

    if (!result.ok) {
        fail(result.error);
        return;
    }

    m_pending_commit = true;
    m_error = false;
    m_error_text.clear();
    ++m_generation;
    m_swap_ms = 0.0;
    m_last_swap_ms = 0.0;
    m_total_ms = now_ms() - m_edit_ms;

    BAMBOO_INFO("hot: gen %d · %.0f ms (espera %.0f · compilar %.0f · %d trozo(s) de %d archivo(s), en proceso)",
                m_generation, m_total_ms, m_detect_ms, m_compile_ms, m_chunks, m_units);
    if (m_hooks.request_frame) m_hooks.request_frame();
}

void Supervisor::commit() {
    if (!m_pending_commit) return;
    m_pending_commit = false;
    if (m_watcher) m_watcher->mark_clean();
    // A save that landed while this generation was compiling is applied next.
    if (m_stale.exchange(false)) start_build();

    // The frame that used the previous generation has been painted: nothing
    // can call into it any more, so its code and its staged copy can go.
    if (m_previous) {
        const std::string retired = m_previous->file();
        m_previous.reset();
        if (!retired.empty() && retired != m_config.module_path) {
            std::error_code error;
            std::filesystem::remove(retired, error);
        }
    }
}

void Supervisor::fail(std::string text) {
    m_error = true;
    m_error_text = std::move(text);
    BAMBOO_ERROR("hot: %s", m_error_text.c_str());
    if (m_hooks.request_frame) m_hooks.request_frame();
}

std::string Supervisor::stage_path() {
    const std::filesystem::path module(m_config.module_path);
    const std::string name = module.stem().string() + "." + std::to_string(++m_staged) +
                             module.extension().string();
    return (std::filesystem::path(m_config.stage_dir) / name).string();
}

Element Supervisor::error_view(Ui& ui) {
    const Theme& theme = ui.theme();
    Element panel = div()
                        .absolute()
                        .left(20.0f)
                        .top(20.0f)
                        .w(px(std::max(320.0f, ui.width() - 40.0f)))
                        .max_h(px(std::max(200.0f, ui.height() - 40.0f)))
                        .p(16.0f)
                        .gap(8.0f)
                        .flex_col()
                        .bg(theme.surface)
                        .border(1.0f, theme.border)
                        .rounded(12.0f)
                        .index(kOverlayIndex + 1);

    Element title = text("hot reload · build failed");
    title.text_color(theme.danger);
    panel.child(title);

    Element hint = text("F5 reintenta · Esc descarta · el último frame bueno sigue vivo");
    hint.text_color(theme.fg_muted);
    panel.child(hint);

    Element body = text(trim(m_error_text));
    body.text_color(theme.fg);
    panel.child(body);
    return panel;
}

Status Supervisor::status() const {
    Status status;
    status.active = m_current != nullptr;
    status.phase = m_busy ? "building" : (m_error ? "error" : "live");
    status.generation = m_generation;
    status.units = m_units;
    status.chunks = m_chunks;
    status.detect_ms = m_detect_ms;
    status.compile_ms = m_compile_ms;
    status.link_ms = m_link_ms;
    status.build_ms = m_last_build_ms;
    status.swap_ms = m_swap_ms;
    status.total_ms = m_total_ms;
    status.last_build_ms = m_last_build_ms;
    status.last_swap_ms = m_last_swap_ms;
    status.error = m_error_text;
    status.module = m_current ? m_current->file() : m_config.module_path;
    return status;
}

} // namespace bamboo::hot
