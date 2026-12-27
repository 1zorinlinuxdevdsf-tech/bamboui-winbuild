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

// Terminal internals, headless: the cell-mode text layout, libvterm's grid,
// the POSIX PTY and the grid -> runs conversion. No window, no GPU.

#include <bamboo/components/terminal/TerminalSession.hpp>
#include <bamboo/components/terminal/TerminalTypes.hpp>

#include "../components/terminal/logic/cells/CellRuns.hpp"
#include "../components/terminal/logic/session/TerminalSession.hpp"
#include "../components/terminal/syntax/syntax.hpp"

#include "text/text_internal.hpp"

#include <cstdio>
#include <string>
#include <thread>
#include <vector>

namespace {

int g_failures = 0;

void check(bool condition, const char* label) {
    if (condition) {
        std::printf("  ok   %s\n", label);
    } else {
        std::printf("  FAIL %s\n", label);
        ++g_failures;
    }
}

const bamboo::txt::Line& cell_line(const std::string& text, float cell_width = 8.0f) {
    bamboo::txt::TextProps props;
    props.size = 13.0f;
    props.line_height = 1.0f;
    props.cell_width = cell_width;
    props.wrap = bamboo::TextWrap::NoWrap;
    props.markdown = false;
    props.font_family = "monospace";
    bamboo::TextRun run;
    run.text = text;
    props.runs = {run};
    static std::string keep;
    keep = text;
    const bamboo::txt::Layout& layout =
        bamboo::txt::layout(bamboo::txt::default_font(), props, keep, 0.0f);
    return layout.lines.front();
}

void test_cell_layout() {
    std::printf("cell layout\n");
    bamboo::txt::init();

    const bamboo::txt::Line& ascii = cell_line("AB");
    check(ascii.glyphs.size() == 2, "two glyphs");
    check(ascii.glyphs[0].x == 0.0f && ascii.glyphs[1].x == 8.0f, "ASCII columns");
    check(ascii.width == 16.0f, "line width is columns * cell");

    const bamboo::txt::Line& wide = cell_line("A\xE4\xB8\xAD" "B"); // A 中 B
    check(wide.glyphs.size() == 3, "wide cluster keeps three glyphs");
    check(wide.glyphs[0].x == 0.0f, "wide: A at 0");
    check(wide.glyphs[1].x == 8.0f, "wide: CJK at column 1");
    check(wide.glyphs[2].x == 24.0f, "wide: B after two columns");
    check(wide.width == 32.0f, "wide line width");

    const bamboo::txt::Line& vs16 = cell_line("\xE2\x9A\xA0\xEF\xB8\x8F" "x"); // ⚠️ x
    check(vs16.glyphs.back().x == 16.0f, "VS16 makes the cell two columns");

    const bamboo::txt::Line& combining = cell_line("e\xCC\x81x"); // e + acute + x
    check(combining.glyphs.back().x == 8.0f, "combining mark stays in the cell");

    const bamboo::txt::Line& ligature = cell_line("fi");
    check(ligature.glyphs.size() == 2, "ligatures are disabled in cell mode");
    check(ligature.glyphs[1].x == 8.0f, "second glyph on its own column");
}

void test_cells_to_runs() {
    std::printf("cells -> runs\n");
    bamboo::terminal::Palette palette = bamboo::terminal::Palette::from_theme(
        bamboo::Theme::dark());
    std::vector<bamboo::terminal::Cell> cells(5);
    for (auto& cell : cells) {
        cell.bg = palette.bg;
        cell.fg = palette.fg;
    }
    cells[0].ch = 'A';
    cells[1].ch = 'B';
    cells[1].fg = bamboo::rgb(0xFF0000);
    cells[2].ch = 'C';
    cells[2].fg = bamboo::rgb(0xFF0000);
    cells[3].ch = 'D';
    cells[3].bg = bamboo::rgb(0x0000FF);
    cells[4].ch = 0x2500; // ─

    const auto row = bamboo::terminal::cells::build_row(cells.data(), 5, palette, 4, true);
    check(row.text.size() == 5, "row text covers every column");
    check(row.runs.size() == 4, "equal styles share a run");
    check(row.runs[1].text == "BC", "run owns only its slice");
    check(row.runs[3].background.visible(), "non-default cell background");
    check(row.boxes.size() == 1 && row.boxes[0].plan == 0x0C, "box drawing is geometry");
    check(row.text[4] == ' ', "box cell leaves a space glyph");

    std::vector<bamboo::terminal::Cell> block_cells(4);
    for (auto& cell : block_cells) {
        cell.bg = palette.bg;
        cell.fg = palette.fg;
    }
    block_cells[0].ch = 0x2588; // █
    block_cells[1].ch = 0x2580; // ▀
    block_cells[2].ch = 0x2591; // ░ shade stays a font glyph
    block_cells[3].ch = 0x259F; // ▟
    const auto block_row =
        bamboo::terminal::cells::build_row(block_cells.data(), 4, palette, -1, false);
    check(block_row.blocks.size() == 3, "blocks and quadrants are engine geometry");
    check(block_row.text.front() == ' ' && block_row.text.back() == ' ',
          "block cells leave a space glyph");
    check(block_row.text.size() > 4, "shade keeps its multi-byte font glyph");
    float rects[4][4];
    check(bamboo::terminal::cells::block_rects(0x2588, rects) == 1 &&
              rects[0][0] == 0.0f && rects[0][2] == 1.0f,
          "full block fills the cell");
    check(bamboo::terminal::cells::block_rects(0x259F, rects) == 3,
          "quadrant ▟ has three rectangles");
    check(!bamboo::terminal::cells::is_local_block(0x2591), "shade is not local geometry");
    check(bamboo::terminal::cells::box_plan(0x2571) != 0, "diagonal box glyph has a plan");
    check(bamboo::terminal::cells::box_plan(0x256D) != 0, "rounded corner has a plan");
    check(bamboo::terminal::cells::box_plan(0x250C) == 0x0A, "┌ is down+right");
    check(bamboo::terminal::cells::box_plan(0x2510) == 0x06, "┐ is down+left");
    check(bamboo::terminal::cells::box_plan(0x2514) == 0x09, "└ is up+right");
    check(bamboo::terminal::cells::box_plan(0x2518) == 0x05, "┘ is up+left");
    check(bamboo::terminal::cells::box_plan(0x2554) == 0x2A, "╔ is double down+right");
}

void test_input_policy() {
    std::printf("input policy\n");
    bamboo::Props defaults_props;
    const bamboo::terminal::Props defaults =
        bamboo::terminal::syntax::from_props(defaults_props);
    check(defaults.keyboard && defaults.pointer && defaults.clicks && defaults.motion &&
              defaults.scroll && defaults.selection && defaults.mouse,
          "interaction flags default to a fully interactive terminal");

    bamboo::Props custom;
    custom.set("keyboard", false)
        .set("pointer", false)
        .set("clicks", false)
        .set("motion", false)
        .set("scroll", false)
        .set("selection", false);
    const bamboo::terminal::Props off =
        bamboo::terminal::syntax::from_props(custom);
    check(!off.keyboard && !off.pointer && !off.clicks && !off.motion && !off.scroll &&
              !off.selection,
          "every interaction flag can be disabled independently");

    bamboo::Props wheel_only;
    wheel_only.set("scroll", false);
    const bamboo::terminal::Props quiet_scroll =
        bamboo::terminal::syntax::from_props(wheel_only);
    check(quiet_scroll.clicks && quiet_scroll.selection && quiet_scroll.keyboard &&
              !quiet_scroll.scroll,
          "disabling only scroll keeps clicks, selection and keyboard active");

    bamboo::terminal::VtParser parser(4, 12);
    check(!parser.mouse_tracking(), "mouse tracking starts disabled");
    check(!parser.mouse_button(1, true, 0, 0, 0),
          "mouse reporting is silent until the CLI enables tracking");
    parser.feed("\x1b[?1000h");
    check(parser.mouse_tracking(), "DECSET 1000 enables mouse tracking");
    parser.feed("\x1b[?1000l");
    check(!parser.mouse_tracking(), "DECRST 1000 disables mouse tracking");
    parser.feed("\x1b[?1000h");
    const bool press_reported = parser.mouse_button(1, true, 1, 2, 0);
    const std::string press_bytes = parser.read_output();
    const bool release_reported = parser.mouse_button(1, false, 1, 2, 0);
    const std::string release_bytes = parser.read_output();
    check(press_reported && !press_bytes.empty() && release_reported &&
              !release_bytes.empty(),
          "a tracked click emits the xterm mouse press and release sequences");
}

void test_parser_and_pty() {
    std::printf("parser + pty\n");
    bamboo::terminal::SessionOptions options;
#if defined(_WIN32)
    options.shell = "cmd.exe";
    options.command = "echo hola";
#else
    options.shell = "/bin/sh";
    options.command = "printf '\\033[31mhola\\033[0m\\n'";
#endif
    options.cols = 20;
    options.rows = 4;
    auto session = bamboo::terminal::Session::spawn(options);
    check(session && session->impl().alive, "PTY spawned");
    if (!session) return;

    auto& impl = session->impl();
    for (int i = 0; i < 200; ++i) {
        std::string data;
        const bool open = impl.pty.read_available(data);
        if (!data.empty()) impl.parser.feed(data);
        if (!open) break;
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
    const auto grid = impl.parser.grid();
    check(grid.size() == size_t(4 * 20), "grid has rows * cols cells");
    check(grid[0].ch == 'h' && grid[1].ch == 'o', "text landed on the grid");
#if !defined(_WIN32)
    check(grid[0].fg.r == 0xE0 && grid[0].fg.g == 0x6C, "ANSI red resolved by palette");
#endif
    check(impl.parser.screen_text(false).find("hola") != std::string::npos,
          "screen text contains the line");
    check(session->text(false).find("hola") != std::string::npos,
          "public Session::text matches the parser");
    session->resize(10, 3);
    check(impl.parser.cols() == 10 && impl.parser.rows() == 3, "Session::resize updates the grid");

    // Selection uses visible grid cells.
    bamboo::terminal::selection_start(impl, 0, 1);
    bamboo::terminal::selection_extend(impl, 0, 3);
    check(bamboo::terminal::selected_text(impl) == "ol", "cell selection text");
}

} // namespace

int main() {
    test_cell_layout();
    test_cells_to_runs();
    test_input_policy();
    test_parser_and_pty();
    if (g_failures == 0) std::printf("all terminal tests passed\n");
    else std::printf("%d terminal test(s) failed\n", g_failures);
    return g_failures == 0 ? 0 : 1;
}