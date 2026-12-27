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
#include <bamboo/components/terminal/TerminalSession.hpp>
#include <bamboo/components/terminal/TerminalTypes.hpp>

#include "../parser/VtParser.hpp"
#include "../pty/PtySession.hpp"

#include <functional>
#include <memory>
#include <string>
#include <string_view>

namespace bamboo {
class Ui;
}

namespace bamboo::terminal {

// Everything behind Session: parser, PTY, selection and the view callbacks.
// Defined here (not in the public header) so app code never sees libvterm.
struct Session::Impl {
    Impl(int cols, int rows, int scrollback)
        : parser(rows, cols, scrollback), cols(cols), rows(rows),
          scrollback_limit(scrollback) {}

    VtParser parser;
    PtySession pty;
    int cols = 80;
    int rows = 24;
    int scrollback_limit = 2000;
    bool alive = false;
    bool exited = false;
    int exit_status = 0;
    // A live ticker owns pump_active. Its PumpState destructor clears the flag
    // when the host drops scheduled callbacks (hot reload), so the next build
    // can start a fresh chain instead of believing the old one is alive.
    bool pump_active = false;
    uint64_t pump_generation = 0;
    std::string last_title{};
    std::string title{};

    // View-facing callbacks (the host's raw on_output/on_exit live on Session).
    std::function<void(std::string_view)> view_on_title;
    std::function<void()> view_on_bell;
    std::function<void(int)> view_on_exit;

    // Last cell the pointer was over (mouse reporting needs it for wheel).
    int mouse_row = 0;
    int mouse_col = 0;
    int last_mods = 0;
    // Left button is down on the grid (drag motion/mouse capture state).
    bool left_down = false;
    // Fractional wheel deltas accumulate here so trackpads emit one event per
    // full notch instead of losing small moves or flooding the CLI.
    float wheel_accum = 0.0f;

    // Selection in visible-grid cells. Row is 0 for the top visible row.
    bool selecting = false;
    int anchor_row = 0, anchor_col = 0;
    int focus_row = 0, focus_col = 0;
};

// Builds (or reattaches) the session a view uses. A host-supplied
// Props::session is registered under props.name and reused as-is.
std::shared_ptr<Session> session_for(Ui& ui, const Props& props);
std::shared_ptr<Session> find_session(std::string_view name);
void erase_session(std::string_view name);

// Reads the PTY, feeds the parser, fires callbacks and reschedules itself at
// 60 Hz. Only runs on the UI thread.
void ensure_pump(Ui& ui, const std::shared_ptr<Session>& session);
// Writes libvterm's pending input bytes (keys, mouse, paste) to the PTY.
void flush_input(Session::Impl& impl);

void selection_start(Session::Impl& impl, int row, int col);
void selection_extend(Session::Impl& impl, int row, int col);
void selection_end(Session::Impl& impl);
void selection_clear(Session::Impl& impl);
// [start_col, end_col) for one visible row, or false when not selected.
bool selection_range(const Session::Impl& impl, int row, int& start_col, int& end_col);
[[nodiscard]] std::string selected_text(const Session::Impl& impl);
[[nodiscard]] std::string all_text(const Session::Impl& impl, bool scrollback);

void resize_session(Session::Impl& impl, int cols, int rows);

} // namespace bamboo::terminal