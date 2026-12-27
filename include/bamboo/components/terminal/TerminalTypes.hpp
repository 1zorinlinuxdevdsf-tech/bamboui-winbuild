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
#include <bamboo/ui/color.hpp>
#include <bamboo/ui/theme.hpp>

#include <array>
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace bamboo::terminal {

class Session;

// One ANSI palette per terminal. The 16 indexed colours are the app's; the
// default fg/bg/cursor and the selection tint come from the theme in
// from_theme(), so a terminal always sits inside the host's look.
struct Palette {
    std::array<Color, 16> ansi{};
    Color fg = colors::white;
    Color bg = colors::black;
    Color cursor = colors::white;
    Color selection = colors::transparent;

    static Palette from_theme(const Theme& theme);
};

enum class CursorStyle : uint8_t { Block, Bar, Underline };

// One terminal view. The shell/session behind it is identified by `name`:
// rebuilding the view (or hot reloading it) keeps the process and scrollback.
struct Props {
    std::string name = "terminal";
    // Empty = $SHELL (or /bin/bash) on POSIX, %COMSPEC% (cmd.exe) on Windows.
    // `command` runs through `shell -c` / `/c` / `-Command` as appropriate.
    std::string shell{};
    std::string command{};
    std::string cwd{};
    std::vector<std::pair<std::string, std::string>> env{};

    std::string font_family = "monospace";
    float font_size = 13.0f;
    float line_height = 1.3f;
    float padding = 0.0f;
    // Corner radius of the terminal surface, in logical px. 0 = square.
    // Per-corner overrides: negative inherits `radius`, 0 keeps that corner
    // square (useful for a terminal docked against a panel edge).
    float radius = 0.0f;
    float radius_tl = -1.0f;
    float radius_tr = -1.0f;
    float radius_br = -1.0f;
    float radius_bl = -1.0f;
    // 0 = derive the grid from the laid-out view (the usual choice).
    int cols = 0;
    int rows = 0;
    int scrollback = 2000;
    // The view overwrites this with ui.theme() unless the host supplied its
    // own palette explicitly (palette_from_theme = false).
    Palette palette{};
    bool palette_from_theme = true;
    CursorStyle cursor = CursorStyle::Block;
    bool copy_on_select = false;
    // Forward mouse events (buttons, motion, wheel) to the CLI through libvterm
    // when the application enables xterm mouse tracking.
    bool mouse = true;
    // When false the terminal surface ignores host IME composition/commit.
    bool ime_enabled = true;

    // ── Interaction policy ──────────────────────────────────────────────────
    // Every switch defaults to true, like a normal terminal. They are
    // independent so a host can, for example, keep clicks and selection while
    // disabling only the wheel, or build a fully inert output surface.
    // The ported click/scroll/wheel rules match InnertaEngine's terminal:
    // mouse tracking wins over local handling, wheel is forwarded one press
    // per notch, and background scrollback skips alt-screen applications.
    bool keyboard = true;   // keys, IME commit and paste shortcuts reach the PTY
    bool pointer = true;    // master pointer switch; false is transparent to hit-testing
    bool clicks = true;     // left/right/middle/extra button press/release handling
    bool motion = true;     // pointer movement reported to the CLI (`mouse`)
    bool scroll = true;     // wheel forwarding and local scrollback
    bool selection = true;  // left-drag text selection

    // A host-owned process (build task, test run). When null the component
    // spawns and owns a shell under `name`.
    std::shared_ptr<Session> session{};

    std::function<void(std::string_view)> on_title;
    std::function<void()> on_bell;
    std::function<void(int)> on_exit;
};

// One screen cell, already resolved against the palette. `extra` carries the
// combining marks / variation selectors that travel with the base character.
// `cont` marks the second column of a wide character: it has no glyph.
struct Cell {
    uint32_t ch = ' ';
    uint32_t extra[5] = {};
    uint8_t extra_count = 0;
    Color fg = colors::white;
    Color bg = colors::black;
    uint16_t attrs = 0; // bit0 bold, 1 italic, 2 underline, 3 reverse, 4 strike
    bool cont = false;
};

} // namespace bamboo::terminal