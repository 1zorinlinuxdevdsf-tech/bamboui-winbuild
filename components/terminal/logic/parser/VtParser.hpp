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
#include <bamboo/components/terminal/TerminalTypes.hpp>

#include <vterm.h>

#include <cstdint>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace bamboo::terminal {

// Thin C++ wrapper over libvterm 0.3.3 (the same vendored copy InnertaEngine
// uses). It owns the screen, the cursor, the scrollback (libvterm 0.3 has
// none) and resolves every cell against the palette before handing it out.
class VtParser {
public:
    explicit VtParser(int rows, int cols, int scrollback = 2000);
    ~VtParser();
    VtParser(const VtParser&) = delete;
    VtParser& operator=(const VtParser&) = delete;

    void feed(std::string_view bytes);
    void resize(int rows, int cols);
    void clear();

    // Visible grid, mixed with the scrollback position (rows * cols cells,
    // row-major). At position 0 the last row is the screen's last row.
    [[nodiscard]] std::vector<Cell> grid() const;
    [[nodiscard]] std::pair<int, int> cursor() const; // (-1,-1) while scrolled up
    [[nodiscard]] bool cursor_visible() const { return cursor_visible_; }
    [[nodiscard]] int scrollback_count() const { return int(scrollback_.size()); }
    [[nodiscard]] int scrollback_position() const { return scrollback_pos_; }
    void set_scrollback_position(int position);
    void scroll_scrollback(int lines);

    [[nodiscard]] bool alt_screen() const { return alt_screen_; }
    // True while the running CLI has enabled xterm mouse tracking (click,
    // drag or any-motion: DECSET 1000/1002/1003).
    [[nodiscard]] bool mouse_tracking() const { return mouse_tracking_; }
    [[nodiscard]] int rows() const { return rows_; }
    [[nodiscard]] int cols() const { return cols_; }

    // Input. Every one of these may append bytes to libvterm's output buffer;
    // the caller drains it with read_output() and writes it to the PTY.
    void key(VTermKey key, VTermModifier mods);
    void unichar(uint32_t codepoint, VTermModifier mods);
    void paste(std::string_view text);
    bool mouse_button(int button, bool pressed, int row, int col, int mods);
    bool mouse_move(int row, int col, int mods);
    [[nodiscard]] std::string read_output();

    void set_palette(const Palette& palette) { palette_ = palette; }
    [[nodiscard]] const Palette& palette() const { return palette_; }
    void set_scrollback_limit(int limit);

    [[nodiscard]] const std::string& title() const { return title_; }
    [[nodiscard]] bool consume_bell();

    // Whole visible screen (or screen + scrollback as one document), trailing
    // spaces trimmed, one newline per row.
    [[nodiscard]] std::string screen_text(bool include_scrollback = false) const;

private:
    Cell to_cell(const VTermScreenCell& cell) const;
    Color color_of(const VTermColor& color, bool background, bool bold) const;
    void push_scrollback(int cols, const VTermScreenCell* cells);
    static int cb_sb_pushline(int cols, const VTermScreenCell* cells, void* user);
    static int cb_settermprop(VTermProp prop, VTermValue* value, void* user);
    static int cb_bell(void* user);

    VTerm* vt_ = nullptr;
    VTermScreen* screen_ = nullptr;
    VTermScreenCallbacks callbacks_{};
    int rows_ = 24;
    int cols_ = 80;
    Palette palette_{};
    std::vector<std::vector<Cell>> scrollback_{};
    int scrollback_pos_ = 0;
    int scrollback_limit_ = 2000;
    bool alt_screen_ = false;
    bool cursor_visible_ = true;
    bool mouse_tracking_ = false;
    std::string title_{};
    std::string title_fragment_{};
    bool bell_ = false;
};

} // namespace bamboo::terminal