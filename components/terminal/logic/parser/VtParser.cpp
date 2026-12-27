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

#include "VtParser.hpp"

#include <unicode/utf8.h>

#include <algorithm>
#include <cstring>

namespace bamboo::terminal {

namespace {

constexpr uint32_t kContinuation = static_cast<uint32_t>(-1);

void append_utf8(std::string& out, uint32_t cp) {
    if (cp == 0) cp = ' ';
    if (cp < 0x80) {
        out.push_back(char(cp));
    } else if (cp < 0x800) {
        out.push_back(char(0xC0 | (cp >> 6)));
        out.push_back(char(0x80 | (cp & 0x3F)));
    } else if (cp < 0x10000) {
        out.push_back(char(0xE0 | (cp >> 12)));
        out.push_back(char(0x80 | ((cp >> 6) & 0x3F)));
        out.push_back(char(0x80 | (cp & 0x3F)));
    } else {
        out.push_back(char(0xF0 | (cp >> 18)));
        out.push_back(char(0x80 | ((cp >> 12) & 0x3F)));
        out.push_back(char(0x80 | ((cp >> 6) & 0x3F)));
        out.push_back(char(0x80 | (cp & 0x3F)));
    }
}

} // namespace

VtParser::VtParser(int rows, int cols, int scrollback)
    : rows_(std::max(1, rows)), cols_(std::max(1, cols)),
      scrollback_limit_(std::max(0, scrollback)) {
    palette_ = Palette::from_theme(Theme::dark());
    vt_ = vterm_new(rows_, cols_);
    vterm_set_utf8(vt_, 1);
    screen_ = vterm_obtain_screen(vt_);
    callbacks_.sb_pushline = &VtParser::cb_sb_pushline;
    callbacks_.settermprop = &VtParser::cb_settermprop;
    callbacks_.bell = &VtParser::cb_bell;
    vterm_screen_set_callbacks(screen_, &callbacks_, this);
    vterm_screen_reset(screen_, 1);
}

VtParser::~VtParser() {
    if (vt_) vterm_free(vt_);
}

void VtParser::feed(std::string_view bytes) {
    if (!vt_ || bytes.empty()) return;
    vterm_input_write(vt_, bytes.data(), bytes.size());
}

void VtParser::resize(int rows, int cols) {
    if (!vt_) return;
    rows = std::max(1, rows);
    cols = std::max(1, cols);
    if (rows == rows_ && cols == cols_) return;
    rows_ = rows;
    cols_ = cols;
    vterm_set_size(vt_, rows_, cols_);
    scrollback_pos_ = std::clamp(scrollback_pos_, 0, int(scrollback_.size()));
}

void VtParser::clear() {
    if (!vt_) return;
    vterm_screen_reset(screen_, 1);
    scrollback_.clear();
    scrollback_pos_ = 0;
    alt_screen_ = false;
    cursor_visible_ = true;
    mouse_tracking_ = false;
    title_.clear();
    title_fragment_.clear();
    bell_ = false;
}

Color VtParser::color_of(const VTermColor& color, bool background, bool bold) const {
    if (color.type & VTERM_COLOR_DEFAULT_BG) return palette_.bg;
    if (color.type & VTERM_COLOR_DEFAULT_FG) return palette_.fg;
    if (VTERM_COLOR_IS_RGB(&color)) {
        return Color{color.rgb.red, color.rgb.green, color.rgb.blue, 255};
    }
    if (VTERM_COLOR_IS_INDEXED(&color)) {
        const int index = color.indexed.idx;
        if (index >= 0 && index < 16) {
            // xterm's bold-bright convention: bold + base colour uses the
            // bright half of the palette.
            const int slot = bold && index < 8 ? index + 8 : index;
            return palette_.ansi[size_t(slot)];
        }
        if (index >= 16 && index < 232) {
            const int i = index - 16;
            const int r = (i / 36) % 6;
            const int g = (i / 6) % 6;
            const int b = i % 6;
            auto channel = [](int v) { return uint8_t(v ? 55 + v * 40 : 0); };
            return Color{channel(r), channel(g), channel(b), 255};
        }
        if (index >= 232 && index < 256) {
            const uint8_t gray = uint8_t(8 + (index - 232) * 10);
            return Color{gray, gray, gray, 255};
        }
    }
    return background ? palette_.bg : palette_.fg;
}

Cell VtParser::to_cell(const VTermScreenCell& cell) const {
    Cell out;
    out.bg = color_of(cell.bg, true, cell.attrs.bold);
    out.fg = color_of(cell.fg, false, cell.attrs.bold);
    if (cell.chars[0] == kContinuation || cell.width == 0) {
        out.cont = true;
        out.ch = ' ';
        return out;
    }
    out.ch = cell.chars[0] ? cell.chars[0] : ' ';
    for (int i = 1; i < VTERM_MAX_CHARS_PER_CELL && cell.chars[i]; ++i) {
        if (out.extra_count < 5) out.extra[out.extra_count++] = cell.chars[i];
    }
    if (cell.attrs.bold) out.attrs |= 1u << 0;
    if (cell.attrs.italic) out.attrs |= 1u << 1;
    if (cell.attrs.underline) out.attrs |= 1u << 2;
    if (cell.attrs.reverse) out.attrs |= 1u << 3;
    if (cell.attrs.strike) out.attrs |= 1u << 4;
    if (out.attrs & (1u << 3)) std::swap(out.fg, out.bg);
    return out;
}

int VtParser::cb_sb_pushline(int cols, const VTermScreenCell* cells, void* user) {
    auto* self = static_cast<VtParser*>(user);
    if (self && cells) self->push_scrollback(cols, cells);
    return 1;
}

int VtParser::cb_settermprop(VTermProp prop, VTermValue* value, void* user) {
    auto* self = static_cast<VtParser*>(user);
    if (!self || !value) return 0;
    switch (prop) {
        case VTERM_PROP_ALTSCREEN:
            self->alt_screen_ = value->boolean != 0;
            if (self->alt_screen_) self->scrollback_pos_ = 0;
            break;
        case VTERM_PROP_CURSORVISIBLE:
            self->cursor_visible_ = value->boolean != 0;
            break;
        case VTERM_PROP_MOUSE:
            self->mouse_tracking_ = value->number != VTERM_PROP_MOUSE_NONE;
            break;
        case VTERM_PROP_TITLE:
        case VTERM_PROP_ICONNAME:
            if (value->string.str) {
                if (value->string.initial) self->title_fragment_.clear();
                self->title_fragment_.append(value->string.str, value->string.len);
                if (value->string.final) {
                    self->title_ = self->title_fragment_;
                    self->title_fragment_.clear();
                }
            }
            break;
        default:
            break;
    }
    // libvterm only stores a terminal property (mouse tracking, alt screen,
    // cursor visibility, …) when the callback returns non-zero. Returning 0
    // here silently dropped DECSET 1000/1002/1003 and broke all CLI mouse
    // reporting.
    return 1;
}

int VtParser::cb_bell(void* user) {
    auto* self = static_cast<VtParser*>(user);
    if (self) self->bell_ = true;
    return 0;
}

void VtParser::push_scrollback(int cols, const VTermScreenCell* cells) {
    if (!cells || alt_screen_) return;
    std::vector<Cell> line;
    line.reserve(size_t(cols));
    for (int c = 0; c < cols; ++c) line.push_back(to_cell(cells[c]));
    scrollback_.push_back(std::move(line));
    // Keep the reader anchored: when the user is scrolled up, an incoming line
    // must not slide the view by one row.
    if (scrollback_pos_ > 0) ++scrollback_pos_;
    while (scrollback_limit_ >= 0 && int(scrollback_.size()) > scrollback_limit_) {
        scrollback_.erase(scrollback_.begin());
        if (scrollback_pos_ > 0) --scrollback_pos_;
    }
    scrollback_pos_ = std::clamp(scrollback_pos_, 0, int(scrollback_.size()));
}

std::vector<Cell> VtParser::grid() const {
    std::vector<Cell> out;
    if (!vt_ || !screen_) return out;
    out.reserve(size_t(rows_ * cols_));
    const int sb_count = int(scrollback_.size());
    const int show = std::clamp(scrollback_pos_, 0, sb_count);
    for (int r = 0; r < rows_; ++r) {
        if (r < show) {
            const int index = sb_count - show + r;
            const auto& row = scrollback_[size_t(index)];
            for (int c = 0; c < cols_; ++c) {
                out.push_back(c < int(row.size()) ? row[size_t(c)] : Cell{});
            }
        } else {
            const int visible_row = r - show;
            for (int c = 0; c < cols_; ++c) {
                VTermScreenCell cell{};
                VTermPos pos{visible_row, c};
                vterm_screen_get_cell(screen_, pos, &cell);
                out.push_back(to_cell(cell));
            }
        }
    }
    return out;
}

std::pair<int, int> VtParser::cursor() const {
    if (!screen_ || scrollback_pos_ > 0) return {-1, -1};
    VTermPos pos{};
    vterm_state_get_cursorpos(vterm_obtain_state(vt_), &pos);
    return {pos.row, pos.col};
}

void VtParser::set_scrollback_position(int position) {
    if (alt_screen_) {
        scrollback_pos_ = 0;
        return;
    }
    scrollback_pos_ = std::clamp(position, 0, int(scrollback_.size()));
}

void VtParser::scroll_scrollback(int lines) {
    set_scrollback_position(scrollback_pos_ + lines);
}

void VtParser::set_scrollback_limit(int limit) {
    scrollback_limit_ = std::max(0, limit);
    while (int(scrollback_.size()) > scrollback_limit_) {
        scrollback_.erase(scrollback_.begin());
        if (scrollback_pos_ > 0) --scrollback_pos_;
    }
    scrollback_pos_ = std::clamp(scrollback_pos_, 0, int(scrollback_.size()));
}

void VtParser::key(VTermKey key, VTermModifier mods) {
    if (vt_) vterm_keyboard_key(vt_, key, mods);
}

void VtParser::unichar(uint32_t codepoint, VTermModifier mods) {
    if (vt_) vterm_keyboard_unichar(vt_, codepoint, mods);
}

void VtParser::paste(std::string_view text) {
    if (!vt_) return;
    vterm_keyboard_start_paste(vt_);
    int32_t i = 0;
    const int32_t length = int32_t(text.size());
    while (i < length) {
        UChar32 cp = 0;
        U8_NEXT(text.data(), i, length, cp);
        if (cp < 0) break;
        vterm_keyboard_unichar(vt_, uint32_t(cp), VTERM_MOD_NONE);
    }
    vterm_keyboard_end_paste(vt_);
}

bool VtParser::mouse_button(int button, bool pressed, int row, int col, int mods) {
    if (!vt_ || !mouse_tracking_) return false;
    const VTermModifier mod = static_cast<VTermModifier>(mods & 0x07);
    // Update the position first: vterm_mouse_button emits at the last known
    // cell, so a click without a preceding move would use a stale cell.
    vterm_mouse_move(vt_, row, col, mod);
    const size_t before = vterm_output_get_buffer_remaining(vt_);
    vterm_mouse_button(vt_, button, pressed, mod);
    return vterm_output_get_buffer_remaining(vt_) < before;
}

bool VtParser::mouse_move(int row, int col, int mods) {
    if (!vt_ || !mouse_tracking_) return false;
    const size_t before = vterm_output_get_buffer_remaining(vt_);
    vterm_mouse_move(vt_, row, col, static_cast<VTermModifier>(mods & 0x07));
    return vterm_output_get_buffer_remaining(vt_) < before;
}

std::string VtParser::read_output() {
    if (!vt_) return {};
    std::string result;
    char buffer[1024];
    size_t n = 0;
    while ((n = vterm_output_read(vt_, buffer, sizeof(buffer))) > 0) {
        result.append(buffer, n);
    }
    return result;
}

bool VtParser::consume_bell() {
    const bool bell = bell_;
    bell_ = false;
    return bell;
}

std::string VtParser::screen_text(bool include_scrollback) const {
    std::string out;
    const int sb_count = include_scrollback ? int(scrollback_.size()) : 0;
    for (int r = 0; r < sb_count; ++r) {
        std::string line;
        for (const Cell& cell : scrollback_[size_t(r)]) {
            if (cell.cont) continue;
            append_utf8(line, cell.ch);
            for (int e = 0; e < cell.extra_count; ++e) append_utf8(line, cell.extra[e]);
        }
        while (!line.empty() && line.back() == ' ') line.pop_back();
        out += line;
        out += '\n';
    }
    if (!screen_) return out;
    for (int r = 0; r < rows_; ++r) {
        std::string line;
        for (int c = 0; c < cols_; ++c) {
            VTermScreenCell raw{};
            vterm_screen_get_cell(screen_, VTermPos{r, c}, &raw);
            const Cell cell = to_cell(raw);
            if (cell.cont) continue;
            append_utf8(line, cell.ch);
            for (int e = 0; e < cell.extra_count; ++e) append_utf8(line, cell.extra[e]);
        }
        while (!line.empty() && line.back() == ' ') line.pop_back();
        out += line;
        if (r + 1 < rows_) out += '\n';
    }
    return out;
}

} // namespace bamboo::terminal