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

#include "ui.hpp"

#include "../logic/cells/CellRuns.hpp"
#include "../logic/session/TerminalSession.hpp"

#include <bamboo/components/text/TextApi.hpp>
#include <bamboo/core/app.hpp>
#include <bamboo/core/keyboard.hpp>
#include <bamboo/ui/cursor.hpp>
#include <bamboo/ui/element.hpp>

#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>

#include <vterm_keycodes.h>

#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

namespace bamboo::terminal::ui {

namespace {

VTermModifier vterm_mods(int mods) {
    int out = VTERM_MOD_NONE;
    if (mods & GLFW_MOD_SHIFT) out |= VTERM_MOD_SHIFT;
    if (mods & GLFW_MOD_CONTROL) out |= VTERM_MOD_CTRL;
    if (mods & GLFW_MOD_ALT) out |= VTERM_MOD_ALT;
    return static_cast<VTermModifier>(out);
}

// xterm mouse protocol modifier bits: 1 shift, 2 alt, 4 ctrl.
int xterm_mods_from_glfw(int mods) {
    int out = 0;
    if (mods & GLFW_MOD_SHIFT) out |= 1;
    if (mods & GLFW_MOD_ALT) out |= 2;
    if (mods & GLFW_MOD_CONTROL) out |= 4;
    return out;
}

int held_xterm_mods(Ui& ui) {
    const int mods = ui.held_modifiers();
    int out = 0;
    if (mods & int(KeyMod::Shift)) out |= 1;
    if (mods & int(KeyMod::Alt)) out |= 2;
    if (mods & int(KeyMod::Control)) out |= 4;
    return out;
}

int vterm_button_from_glfw(int button) {
    if (button == GLFW_MOUSE_BUTTON_LEFT) return 1;
    if (button == GLFW_MOUSE_BUTTON_MIDDLE) return 2;
    if (button == GLFW_MOUSE_BUTTON_RIGHT) return 3;
    if (button >= GLFW_MOUSE_BUTTON_4) {
        return std::min(11, 8 + (button - GLFW_MOUSE_BUTTON_4));
    }
    return 0;
}

VTermKey map_key(int key) {
    switch (key) {
        case GLFW_KEY_ENTER:
        case GLFW_KEY_KP_ENTER: return VTERM_KEY_ENTER;
        case GLFW_KEY_TAB: return VTERM_KEY_TAB;
        case GLFW_KEY_BACKSPACE: return VTERM_KEY_BACKSPACE;
        case GLFW_KEY_ESCAPE: return VTERM_KEY_ESCAPE;
        case GLFW_KEY_UP: return VTERM_KEY_UP;
        case GLFW_KEY_DOWN: return VTERM_KEY_DOWN;
        case GLFW_KEY_LEFT: return VTERM_KEY_LEFT;
        case GLFW_KEY_RIGHT: return VTERM_KEY_RIGHT;
        case GLFW_KEY_INSERT: return VTERM_KEY_INS;
        case GLFW_KEY_DELETE: return VTERM_KEY_DEL;
        case GLFW_KEY_HOME: return VTERM_KEY_HOME;
        case GLFW_KEY_END: return VTERM_KEY_END;
        case GLFW_KEY_PAGE_UP: return VTERM_KEY_PAGEUP;
        case GLFW_KEY_PAGE_DOWN: return VTERM_KEY_PAGEDOWN;
        case GLFW_KEY_F1: return static_cast<VTermKey>(VTERM_KEY_FUNCTION(1));
        case GLFW_KEY_F2: return static_cast<VTermKey>(VTERM_KEY_FUNCTION(2));
        case GLFW_KEY_F3: return static_cast<VTermKey>(VTERM_KEY_FUNCTION(3));
        case GLFW_KEY_F4: return static_cast<VTermKey>(VTERM_KEY_FUNCTION(4));
        case GLFW_KEY_F5: return static_cast<VTermKey>(VTERM_KEY_FUNCTION(5));
        case GLFW_KEY_F6: return static_cast<VTermKey>(VTERM_KEY_FUNCTION(6));
        case GLFW_KEY_F7: return static_cast<VTermKey>(VTERM_KEY_FUNCTION(7));
        case GLFW_KEY_F8: return static_cast<VTermKey>(VTERM_KEY_FUNCTION(8));
        case GLFW_KEY_F9: return static_cast<VTermKey>(VTERM_KEY_FUNCTION(9));
        case GLFW_KEY_F10: return static_cast<VTermKey>(VTERM_KEY_FUNCTION(10));
        case GLFW_KEY_F11: return static_cast<VTermKey>(VTERM_KEY_FUNCTION(11));
        case GLFW_KEY_F12: return static_cast<VTermKey>(VTERM_KEY_FUNCTION(12));
        default: return VTERM_KEY_NONE;
    }
}

void copy_selection(Ui& ui, const Session::Impl& impl) {
    const std::string text = selected_text(impl);
    if (!text.empty()) ui.set_clipboard_text(text);
}

void paste_clipboard(Ui& ui, Session::Impl& impl) {
    const std::string text = ui.get_clipboard_text();
    if (text.empty()) return;
    impl.parser.paste(text);
    flush_input(impl);
}

bool handle_key(Ui& ui, Session::Impl& impl, int key, int action, int mods,
                bool allow_scroll) {
    if (action != GLFW_PRESS && action != GLFW_REPEAT) return false;
    impl.last_mods = mods;
    const bool ctrl = (mods & GLFW_MOD_CONTROL) != 0;
    const bool shift = (mods & GLFW_MOD_SHIFT) != 0;
    const bool alt = (mods & GLFW_MOD_ALT) != 0;

    // Ctrl+Shift+C/V is the terminal convention: plain Ctrl+C must reach the
    // foreground process as 0x03.
    if (ctrl && shift && key == GLFW_KEY_C) {
        copy_selection(ui, impl);
        return true;
    }
    if (ctrl && shift && key == GLFW_KEY_V) {
        paste_clipboard(ui, impl);
        return true;
    }
    if (allow_scroll && shift && key == GLFW_KEY_PAGE_UP) {
        impl.parser.scroll_scrollback(impl.parser.rows());
        selection_clear(impl);
        ui.request_repaint();
        return true;
    }
    if (allow_scroll && shift && key == GLFW_KEY_PAGE_DOWN) {
        impl.parser.scroll_scrollback(-impl.parser.rows());
        selection_clear(impl);
        ui.request_repaint();
        return true;
    }
    if (allow_scroll && ctrl && shift && key == GLFW_KEY_HOME) {
        impl.parser.set_scrollback_position(impl.parser.scrollback_count());
        selection_clear(impl);
        ui.request_repaint();
        return true;
    }
    if (allow_scroll && ctrl && shift && key == GLFW_KEY_END) {
        impl.parser.set_scrollback_position(0);
        selection_clear(impl);
        ui.request_repaint();
        return true;
    }

    // Ctrl+letter on any keyboard layout: the character event may not fire for
    // control chords, so send the C0 byte explicitly.
    if (ctrl && !alt && key >= GLFW_KEY_A && key <= GLFW_KEY_Z) {
        impl.parser.unichar(uint32_t('a' + (key - GLFW_KEY_A)), VTERM_MOD_CTRL);
        flush_input(impl);
        return true;
    }
    if (ctrl && !alt && key == GLFW_KEY_SPACE) {
        impl.parser.unichar(' ', VTERM_MOD_CTRL);
        flush_input(impl);
        return true;
    }

    const VTermKey mapped = map_key(key);
    if (mapped != VTERM_KEY_NONE) {
        impl.parser.key(mapped, vterm_mods(mods));
        flush_input(impl);
        return true;
    }
    return false;
}

bool handle_char(Ui& ui, Session::Impl& impl, unsigned int codepoint) {
    (void)ui;
    if (codepoint == 0 || codepoint < 0x20) return false;
    // The char callback already carries the final committed text. Only a real
    // Alt chord becomes the xterm ESC prefix: AltGr reports Ctrl+Alt on X11
    // layouts, and prefixing those chars would turn every \ into ESC+\.
    VTermModifier mods = VTERM_MOD_NONE;
    if ((impl.last_mods & GLFW_MOD_ALT) && !(impl.last_mods & GLFW_MOD_CONTROL)) {
        mods = VTERM_MOD_ALT;
    }
    impl.parser.unichar(codepoint, mods);
    flush_input(impl);
    return true;
}

struct CellPoint {
    int row = 0;
    int col = 0;
};

CellPoint cell_at(float x, float y, float padding, float cell_w, float line_h, int cols,
                  int rows) {
    const float local_x = std::max(0.0f, x - padding);
    const float local_y = std::max(0.0f, y - padding);
    CellPoint point;
    point.col = std::clamp(int(std::floor(local_x / std::max(1.0f, cell_w))), 0,
                           std::max(0, cols - 1));
    point.row = std::clamp(int(std::floor(local_y / std::max(1.0f, line_h))), 0,
                           std::max(0, rows - 1));
    return point;
}

float snap_px(float value, float scale) {
    return std::round(value * scale) / scale;
}

float device_px(float scale) { return 1.0f / std::max(0.25f, scale); }

void add_rect(Element& row, float x0, float y0, float x1, float y1, Color color) {
    if (x1 <= x0 || y1 <= y0) return;
    row.child(div().absolute().left(x0).top(y0).w(px(x1 - x0)).h(px(y1 - y0)).bg(color));
}

// Thick segment for diagonals and rounded corners. Straight box arms stay as
// axis-aligned rects (crisper); this handles the arbitrary angle the same way
// a terminal renderer strokes a line.
void add_segment(Element& row, float x0, float y0, float x1, float y1, float thickness,
                 Color color) {
    const float dx = x1 - x0;
    const float dy = y1 - y0;
    const float length = std::sqrt(dx * dx + dy * dy);
    if (length <= 0.0f || thickness <= 0.0f) return;
    const float nx = -dy / length * thickness * 0.5f;
    const float ny = dx / length * thickness * 0.5f;
    const float min_x = std::min(std::min(x0 + nx, x1 + nx), std::min(x0 - nx, x1 - nx));
    const float max_x = std::max(std::max(x0 + nx, x1 + nx), std::max(x0 - nx, x1 - nx));
    const float min_y = std::min(std::min(y0 + ny, y1 + ny), std::min(y0 - ny, y1 - ny));
    const float max_y = std::max(std::max(y0 + ny, y1 + ny), std::max(y0 - ny, y1 - ny));
    Element el = div().absolute().left(min_x).top(min_y)
                      .w(px(std::max(device_px(1.0f), max_x - min_x)))
                      .h(px(std::max(device_px(1.0f), max_y - min_y)));
    el.polygon_points({{x0 + nx - min_x, y0 + ny - min_y},
                       {x1 + nx - min_x, y1 + ny - min_y},
                       {x1 - nx - min_x, y1 - ny - min_y},
                       {x0 - nx - min_x, y0 - ny - min_y}},
                      color, 0.0f);
    row.child(std::move(el));
}

// Rounded box-drawing corners (╭ ╮ ╰ ╯): arms stop at the arc radius and a
// quarter circle joins them. Snap + bleed keep the stroke touching the cell
// edges and the neighbouring straight segments.
void add_rounded_corner(Element& row, const cells::BoxGlyph& box, float cell_w,
                        float line_h, float scale, float x0, float x1, float y0, float y1,
                        float cx, float cy, float t, float bleed) {
    const float radius = snap_px(std::min(x1 - x0, y1 - y0) * 0.35f, scale);
    const float r = std::max(device_px(scale), radius);
    auto hline = [&](float ax, float bx, float y) {
        add_rect(row, std::min(ax, bx) - bleed, y - t * 0.5f, std::max(ax, bx) + bleed,
                 y + t * 0.5f, box.color);
    };
    auto vline = [&](float ay, float by, float x) {
        add_rect(row, x - t * 0.5f, std::min(ay, by) - bleed, x + t * 0.5f,
                 std::max(ay, by) + bleed, box.color);
    };
    auto arc = [&](float center_x, float center_y, float a0, float a1) {
        constexpr int kSegments = 5;
        float px0 = center_x + r * std::cos(a0);
        float py0 = center_y + r * std::sin(a0);
        for (int i = 1; i <= kSegments; ++i) {
            const float a = a0 + (a1 - a0) * (float(i) / float(kSegments));
            const float px1 = center_x + r * std::cos(a);
            const float py1 = center_y + r * std::sin(a);
            add_segment(row, px0, py0, px1, py1, t, box.color);
            px0 = px1;
            py0 = py1;
        }
    };

    constexpr float kPi = 3.14159265358979323846f;
    switch (box.codepoint) {
        case 0x256D: // ╭
            hline(cx + r, x1, cy);
            vline(cy + r, y1, cx);
            arc(cx + r, cy + r, kPi, kPi * 1.5f);
            break;
        case 0x256E: // ╮
            hline(x0, cx - r, cy);
            vline(cy + r, y1, cx);
            arc(cx - r, cy + r, kPi * 1.5f, kPi * 2.0f);
            break;
        case 0x256F: // ╯
            hline(x0, cx - r, cy);
            vline(y0, cy - r, cx);
            arc(cx - r, cy - r, 0.0f, kPi * 0.5f);
            break;
        case 0x2570: // ╰
            hline(cx + r, x1, cy);
            vline(y0, cy - r, cx);
            arc(cx + r, cy - r, kPi * 0.5f, kPi);
            break;
        default: break;
    }
}

void add_box_geometry(Element& row, const cells::BoxGlyph& box, float cell_w,
                      float line_h, float scale) {
    const float px = device_px(scale);
    const float bleed = px * 0.5f;
    const float x0 = snap_px(float(box.col) * cell_w, scale);
    const float x1 = snap_px(float(box.col + box.width) * cell_w, scale);
    const float y0 = 0.0f;
    const float y1 = snap_px(line_h, scale);
    const float cx = snap_px((x0 + x1) * 0.5f, scale);
    const float cy = snap_px((y0 + y1) * 0.5f, scale);
    const bool heavy = (box.plan & 0x10) != 0;
    const bool dbl = (box.plan & 0x20) != 0;
    // Innerta: t = max(1px, round(cellH / (heavy||double ? 6 : 9))). Working
    // in device pixels keeps the stroke exactly one/two pixels and the joins
    // on the pixel grid.
    const float device_line_h = (y1 - y0) * scale;
    const float t = std::max(
        px, std::round(device_line_h / (heavy || dbl ? 6.0f : 9.0f)) / scale);

    // Rounded corners get a real arc; the square arms would lose the glyph's
    // rounded look even though they would join.
    if (box.codepoint >= 0x256D && box.codepoint <= 0x2570) {
        add_rounded_corner(row, box, cell_w, line_h, scale, x0, x1, y0, y1, cx, cy, t,
                           bleed);
        return;
    }

    // Diagonals (╱ ╲ ╳) are strokes between cell corners, not font glyphs.
    const bool diag_a = (box.plan & 0x80) != 0;
    const bool diag_b = (box.plan & 0x40) != 0;
    if (diag_a) add_segment(row, x0, y0, x1, y1, t, box.color);
    if (diag_b) add_segment(row, x1, y0, x0, y1, t, box.color);

    auto hline = [&](float ax, float bx, float y, float th) {
        add_rect(row, std::min(ax, bx) - bleed, y - th * 0.5f, std::max(ax, bx) + bleed,
                 y + th * 0.5f, box.color);
    };
    auto vline = [&](float ay, float by, float x, float th) {
        add_rect(row, x - th * 0.5f, std::min(ay, by) - bleed, x + th * 0.5f,
                 std::max(ay, by) + bleed, box.color);
    };

    if (dbl) {
        const bool up = (box.plan & 0x01) != 0;
        const bool down = (box.plan & 0x02) != 0;
        const bool left = (box.plan & 0x04) != 0;
        const bool right = (box.plan & 0x08) != 0;

        // The two rails of a double line sit at +/-t. At a corner the outer
        // rail meets the outer rail of the other axis; the inner meets inner.
        // Starting both at the cell centre (the old code) left a 2t notch at
        // every corner. These endpoints make the double outline continuous.
        if (up && down) {
            vline(y0, y1, cx - t, t);
            vline(y0, y1, cx + t, t);
        } else if (down) {
            const float left_start = right ? cy - t : cy + t;
            const float right_start = (left && !right) ? cy - t : cy + t;
            vline(left_start, y1, cx - t, t);
            vline(right_start, y1, cx + t, t);
        } else if (up) {
            const float left_end = right ? cy + t : cy - t;
            const float right_end = (left && !right) ? cy + t : cy - t;
            vline(y0, left_end, cx - t, t);
            vline(y0, right_end, cx + t, t);
        }
        if (left && right) {
            hline(x0, x1, cy - t, t);
            hline(x0, x1, cy + t, t);
        } else if (left) {
            const float upper_end = down ? cx + t : cx - t;
            const float lower_end = down ? cx - t : cx + t;
            hline(x0, upper_end, cy - t, t);
            hline(x0, lower_end, cy + t, t);
        } else if (right) {
            const float upper_start = down ? cx - t : cx + t;
            const float lower_start = down ? cx + t : cx - t;
            hline(upper_start, x1, cy - t, t);
            hline(lower_start, x1, cy + t, t);
        }
        return;
    }

    if (box.plan & 0x04) hline(x0, cx, cy, t);
    if (box.plan & 0x08) hline(cx, x1, cy, t);
    if (box.plan & 0x01) vline(y0, cy, cx, t);
    if (box.plan & 0x02) vline(cy, y1, cx, t);
}

void add_block_geometry(Element& row, const cells::BlockGlyph& block, float cell_w,
                        float line_h, float scale) {
    float rects[4][4];
    const int count = cells::block_rects(block.codepoint, rects);
    if (count <= 0) return;
    const float x0 = snap_px(float(block.col) * cell_w, scale);
    const float x1 = snap_px(float(block.col + block.width) * cell_w, scale);
    const float y0 = 0.0f;
    const float y1 = snap_px(line_h, scale);
    const float bleed = 0.5f * device_px(scale);
    for (int i = 0; i < count; ++i) {
        float left = snap_px(x0 + (x1 - x0) * rects[i][0], scale);
        float top = snap_px(y0 + (y1 - y0) * rects[i][1], scale);
        float right = snap_px(x0 + (x1 - x0) * rects[i][2], scale);
        float bottom = snap_px(y0 + (y1 - y0) * rects[i][3], scale);
        // Bleed internal shared edges (quadrant seams) but never outside the
        // cell: a full block must not paint over the neighbouring glyph.
        left = std::max(x0, left - bleed);
        top = std::max(y0, top - bleed);
        right = std::min(x1, right + bleed);
        bottom = std::min(y1, bottom + bleed);
        add_rect(row, left, top, right, bottom, block.color);
    }
}

} // namespace

Element build(Ui& ui, const Props& props_in) {
    Props props = props_in;
    if (props.name.empty()) props.name = "terminal";
    if (props.palette_from_theme) props.palette = Palette::from_theme(ui.theme());
    if (props.cols < 0) props.cols = 0;
    if (props.rows < 0) props.rows = 0;

    std::shared_ptr<Session> session = session_for(ui, props);
    ensure_pump(ui, session);
    Session::Impl& impl = session->impl();
    if (props.cols > 0 && props.rows > 0) resize_session(impl, props.cols, props.rows);

    // Normal text nodes lay out at Style::font_size (the core does not apply
    // txt::api::text_scale); ask measure for the same effective size so the
    // cell grid and the shaped glyphs agree in every host.
    const float scale = std::max(0.25f, ui.scale());
    const float text_scale = std::max(0.25f, txt::api::text_scale());
    const float font_size = std::max(1.0f, props.font_size);
    const float line_height = std::max(0.5f, props.line_height);
    // Innerta's grid correction: the emulator cell is the one that positions
    // the glyphs, and it is snapped to whole device pixels. With fractional
    // cellW/cellH adjacent block/box geometry lands on half pixels and leaves
    // seams. Text still shapes at the fractional font size, but every column
    // starts on a device pixel edge.
    float cell_w = txt::api::measure("M", font_size / text_scale, 0.0f,
                                     props.font_family, FontWeight::Regular, false)
                       .width;
    if (cell_w <= 0.0f) cell_w = font_size * 0.6f;
    cell_w = std::max(device_px(scale), snap_px(cell_w, scale));
    const float line_h =
        std::max(device_px(scale), snap_px(font_size * line_height, scale));
    const float leading = line_h / font_size;
    const float padding = std::max(0.0f, snap_px(props.padding, scale));

    const bool focused = ui.surface_focused(props.name);
    const bool cursor_on =
        focused && ui.caret_visible() && impl.parser.cursor_visible() &&
        impl.parser.scrollback_position() == 0;
    const auto [cursor_row, cursor_col] = impl.parser.cursor();
    const int cols = impl.parser.cols();
    const int rows = impl.parser.rows();
    const auto grid = impl.parser.grid();

    const float base_radius = std::max(0.0f, props.radius);
    const auto corner_radius = [base_radius](float value) {
        return value < 0.0f ? base_radius : std::max(0.0f, value);
    };
    const float radius_tl = corner_radius(props.radius_tl);
    const float radius_tr = corner_radius(props.radius_tr);
    const float radius_br = corner_radius(props.radius_br);
    const float radius_bl = corner_radius(props.radius_bl);

    const bool pointer_on = props.pointer;
    const bool clicks_on = pointer_on && props.clicks;
    const bool scroll_on = pointer_on && props.scroll;

    Element root = div().flex_col().size_full().bg(props.palette.bg).clip();
    root.rounded_tl(radius_tl).rounded_tr(radius_tr).rounded_br(radius_br).rounded_bl(radius_bl);
    // Pointer shape follows the CLI: a plain shell uses the text I-beam the
    // core gives focusable surfaces (you are selecting text); once the running
    // app enables mouse tracking (click/drag/hover reporting) the pointer
    // switches to the normal arrow because those gestures belong to the app.
    const bool cli_mouse_active =
        props.mouse && (props.clicks || props.motion) && impl.parser.mouse_tracking();
    root.key(props.name).focusable().ime_enabled(props.keyboard && props.ime_enabled)
        .cursor(cli_mouse_active ? Cursor::Arrow : Cursor::IBeam);
    if (!pointer_on) root.ignore_pointer(true);
    if (padding > 0.0f) root.p(padding);

    Element content = div().flex_col().w(px(float(cols) * cell_w)).h(px(float(rows) * line_h));

    for (int row = 0; row < rows; ++row) {
        const bool block_cursor =
            cursor_on && props.cursor == CursorStyle::Block && row == cursor_row;
        cells::RowRuns row_data =
            cells::build_row(grid.data() + size_t(row * cols), cols, props.palette,
                             block_cursor ? cursor_col : -1, block_cursor);
        Element row_el = div().flex_row().w(px(float(cols) * cell_w)).h(px(line_h)).clip();
        row_el.style().position = PositionMode::Relative;

        Element glyphs = text(row_data.text.empty() ? std::string(" ") : row_data.text);
        if (!props.font_family.empty()) glyphs.font_family(props.font_family);
        glyphs.text_size(font_size)
            .leading(leading)
            .text_wrap(TextWrap::NoWrap)
            .text_selectable(false)
            .text_color(props.palette.fg)
            .cell_grid(cell_w);
        glyphs.text_runs(std::move(row_data.runs));
        row_el.child(glyphs);

        for (const cells::BlockGlyph& block : row_data.blocks) {
            add_block_geometry(row_el, block, cell_w, line_h, scale);
        }
        for (const cells::BoxGlyph& box : row_data.boxes) {
            add_box_geometry(row_el, box, cell_w, line_h, scale);
        }

        int sel_start = 0, sel_end = 0;
        if (selection_range(impl, row, sel_start, sel_end) && sel_end > sel_start) {
            row_el.child(div().absolute().left(float(sel_start) * cell_w).top(0.0f)
                             .w(px(float(sel_end - sel_start) * cell_w)).h(px(line_h))
                             .bg(props.palette.selection));
        }

        if (cursor_on && row == cursor_row && cursor_col >= 0 &&
            props.cursor != CursorStyle::Block) {
            const float thickness = std::max(1.0f, std::round(line_h * 0.12f));
            if (props.cursor == CursorStyle::Bar) {
                row_el.child(div().absolute().left(float(cursor_col) * cell_w).top(0.0f)
                                 .w(px(thickness)).h(px(line_h)).bg(props.palette.cursor));
            } else {
                row_el.child(div().absolute().left(float(cursor_col) * cell_w)
                                 .top(line_h - thickness)
                                 .w(px(cell_w)).h(px(thickness)).bg(props.palette.cursor));
            }
        }

        content.child(std::move(row_el));
    }

    root.child(std::move(content));

    const int fixed_cols = props.cols;
    const int fixed_rows = props.rows;
    root.on_layout([&ui, session, padding, cell_w, line_h, fixed_cols,
                    fixed_rows](Rect rect) {
        Session::Impl& state = session->impl();
        const int next_cols =
            fixed_cols > 0
                ? fixed_cols
                : std::max(1, int(std::floor((rect.w - padding * 2.0f) / cell_w)));
        const int next_rows =
            fixed_rows > 0
                ? fixed_rows
                : std::max(1, int(std::floor((rect.h - padding * 2.0f) / line_h)));
        // The first layout passes can see a 1x1 box while the parent is still
        // being sized. Giving the PTY a 1-row window makes full-screen apps
        // redraw for nothing; wait for a usable grid.
        if (next_cols < 2 || next_rows < 2) return;
        if (next_cols == state.cols && next_rows == state.rows) return;
        resize_session(state, next_cols, next_rows);
        ui.request_repaint();
    });

    if (props.keyboard) {
        root.on_key([&ui, session, scroll_on](int key, int action, int mods) {
            return handle_key(ui, session->impl(), key, action, mods, scroll_on);
        });
        root.on_char([&ui, session](unsigned int codepoint) {
            return handle_char(ui, session->impl(), codepoint);
        });
        root.on_ime_commit([&ui, session](std::string_view text) {
            Session::Impl& state = session->impl();
            state.last_mods = 0;
            size_t i = 0;
            while (i < text.size()) {
                const unsigned char c = static_cast<unsigned char>(text[i]);
                uint32_t cp = 0;
                size_t len = 1;
                if (c < 0x80) {
                    cp = c;
                } else if ((c & 0xE0) == 0xC0 && i + 1 < text.size()) {
                    cp = ((c & 0x1F) << 6) | (static_cast<unsigned char>(text[i + 1]) & 0x3F);
                    len = 2;
                } else if ((c & 0xF0) == 0xE0 && i + 2 < text.size()) {
                    cp = ((c & 0x0F) << 12) |
                         ((static_cast<unsigned char>(text[i + 1]) & 0x3F) << 6) |
                         (static_cast<unsigned char>(text[i + 2]) & 0x3F);
                    len = 3;
                } else if ((c & 0xF8) == 0xF0 && i + 3 < text.size()) {
                    cp = ((c & 0x07) << 18) |
                         ((static_cast<unsigned char>(text[i + 1]) & 0x3F) << 12) |
                         ((static_cast<unsigned char>(text[i + 2]) & 0x3F) << 6) |
                         (static_cast<unsigned char>(text[i + 3]) & 0x3F);
                    len = 4;
                } else {
                    cp = 0xFFFD;
                }
                i += len;
                if (cp >= 0x20) handle_char(ui, state, cp);
            }
            flush_input(state);
            ui.request_repaint();
        });
        root.on_ime_delete_surrounding([](int, int) { return false; });
    }

    if (scroll_on) {
        root.on_wheel([&ui, session, props](float, float dy) {
            if (dy == 0.0f) return true;
            Session::Impl& state = session->impl();
            // Trackpads send many small deltas: accumulate them so one full
            // notch emits one wheel press, never three and never none.
            state.wheel_accum += dy;
            int steps = 0;
            while (state.wheel_accum >= 1.0f) {
                state.wheel_accum -= 1.0f;
                ++steps;
            }
            while (state.wheel_accum <= -1.0f) {
                state.wheel_accum += 1.0f;
                --steps;
            }
            if (steps == 0) return true;

            bool forwarded = false;
            if (props.mouse) {
                // xterm wheel is buttons 4/5 and has no release: sending one
                // would arrive as legacy button 3 / a click in some CLIs.
                const int btn = steps > 0 ? 4 : 5;
                const int mods = held_xterm_mods(ui);
                for (int i = 0; i < std::abs(steps); ++i) {
                    forwarded |= state.parser.mouse_button(btn, true, state.mouse_row,
                                                           state.mouse_col, mods);
                }
                if (forwarded) flush_input(state);
            }
            if (!forwarded && !state.parser.alt_screen() &&
                state.parser.scrollback_count() > 0) {
                const int cur = state.parser.scrollback_position();
                const int max = state.parser.scrollback_count();
                state.parser.set_scrollback_position(
                    std::clamp(cur + steps * 3, 0, max));
                selection_clear(state);
                ui.request_repaint();
            }
            return true;
        });
    }

    if (pointer_on) {
        // Motion reporting: updates the cell under the pointer for wheel
        // routing and forwards hover motion to a mouse-tracking CLI. While a
        // left drag is captured, on_pointer_move owns the report instead.
        root.on_hover_move([&ui, session, props, padding, cell_w, line_h, cols,
                            rows](float x, float y) {
            Session::Impl& state = session->impl();
            const CellPoint cell = cell_at(x, y, padding, cell_w, line_h, cols, rows);
            state.mouse_row = cell.row;
            state.mouse_col = cell.col;
            if (state.left_down || !props.motion || !props.mouse) return;
            if (state.parser.mouse_move(cell.row, cell.col, held_xterm_mods(ui))) {
                flush_input(state);
            }
        });
    }

    if (pointer_on && (props.clicks || props.selection)) {
        root.on_pointer_down([&ui, session, props, padding, cell_w, line_h, cols,
                              rows](float x, float y) {
            Session::Impl& state = session->impl();
            const CellPoint cell = cell_at(x, y, padding, cell_w, line_h, cols, rows);
            state.mouse_row = cell.row;
            state.mouse_col = cell.col;
            state.left_down = true;
            const int mods = held_xterm_mods(ui);
            // Forward the press even if local selection is enabled: a TUI can
            // receive its click while the drag still selects cells.
            if (props.clicks && props.mouse) {
                if (state.parser.mouse_button(1, true, cell.row, cell.col, mods)) {
                    flush_input(state);
                }
            }
            if (props.selection) {
                selection_start(state, cell.row, cell.col);
                ui.request_repaint();
            } else {
                selection_clear(state);
            }
        });

        if (props.selection || (props.motion && props.mouse)) {
            root.on_pointer_move([&ui, session, props, padding, cell_w, line_h, cols,
                                  rows](float x, float y) {
                Session::Impl& state = session->impl();
                const CellPoint cell = cell_at(x, y, padding, cell_w, line_h, cols, rows);
                state.mouse_row = cell.row;
                state.mouse_col = cell.col;
                if (props.selection && state.selecting) {
                    selection_extend(state, cell.row, cell.col);
                    ui.request_repaint();
                }
                if (state.left_down && props.motion && props.mouse) {
                    if (state.parser.mouse_move(cell.row, cell.col, held_xterm_mods(ui))) {
                        flush_input(state);
                    }
                }
            });
        }

        root.on_pointer_up([&ui, session, props, padding, cell_w, line_h, cols,
                            rows](float x, float y) {
            Session::Impl& state = session->impl();
            const CellPoint cell = cell_at(x, y, padding, cell_w, line_h, cols, rows);
            state.mouse_row = cell.row;
            state.mouse_col = cell.col;
            state.left_down = false;
            if (props.clicks && props.mouse &&
                state.parser.mouse_button(1, false, cell.row, cell.col, held_xterm_mods(ui))) {
                flush_input(state);
            }
            if (state.selecting) {
                selection_end(state);
                if (props.selection && props.copy_on_select) copy_selection(ui, state);
                ui.request_repaint();
            }
        });

        // Right / middle / extra buttons: forwarded to libvterm when the CLI
        // asked for mouse tracking; middle pastes the selection, right clears
        // it, and all of them are consumed so they never fall through as clicks.
        if (props.clicks) {
            root.on_pointer_button([&ui, session, props, padding, cell_w, line_h, cols,
                                    rows](int button, int action, int mods, float x,
                                          float y) -> bool {
                if (button == GLFW_MOUSE_BUTTON_LEFT) return false;
                Session::Impl& state = session->impl();
                const CellPoint cell = cell_at(x, y, padding, cell_w, line_h, cols, rows);
                state.mouse_row = cell.row;
                state.mouse_col = cell.col;
                const bool press = action == GLFW_PRESS;
                const int vterm_btn = vterm_button_from_glfw(button);
                if (props.mouse && vterm_btn != 0) {
                    if (state.parser.mouse_button(vterm_btn, press, cell.row, cell.col,
                                                  xterm_mods_from_glfw(mods))) {
                        flush_input(state);
                    }
                }
                if (button == GLFW_MOUSE_BUTTON_MIDDLE && press && props.selection) {
                    const std::string text = selected_text(state);
                    if (!text.empty()) {
                        state.parser.paste(text);
                        flush_input(state);
                    }
                }
                if (button == GLFW_MOUSE_BUTTON_RIGHT && press) {
                    selection_clear(state);
                    ui.request_repaint();
                }
                return true;
            });
        }
    }

    return root;
}

} // namespace bamboo::terminal::ui