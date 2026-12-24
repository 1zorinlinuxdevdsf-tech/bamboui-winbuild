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

#include "commands.hpp"

#include "../../logic/editor_state.hpp"
#include "../minimap/minimap_ui.hpp"
#include "../viewport/viewport.hpp"

#include <bamboo/core/app.hpp>
#include <bamboo/core/frame.hpp>
#include <bamboo/ui/theme.hpp>

#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>

#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

namespace bamboo::code_editor::ui::input {

namespace {

using namespace logic;

bool apply_zoom(EditorState& state, Ui& ui, const CodeEditorProps& props,
                  float new_zoom) {
    new_zoom = clamp_editor_zoom(new_zoom);
    if (new_zoom == state.zoom) return true;
    const float ratio = state.zoom > 0.0f ? new_zoom / state.zoom : 1.0f;
    state.zoom = new_zoom;
    // Rescale the scroll offset by the size ratio so the same content stays
    // anchored under the (stationary) pointer instead of jumping.
    const std::string key = props.name + "::scroll";
    ui.set_scroll_offset(key, ui.scroll_offset(key) * ratio);
    // Zoom changes the built font size: a repaint of the old tree is not
    // enough, the tree must rebuild (request_repaint marks it dirty).
    ui.request_repaint();
    return true;
}

// Registrable shortcuts, consulted before the built-in key map so hosts can
// rebind (or unbind) them through the public API. Zoom is the built-in
// consumer; repeat events keep zooming while held.
bool handle_editor_shortcut(EditorState& state, Ui& ui, const CodeEditorProps& props,
                            int key, int mods) {
    for (const EditorShortcutAction action :
         {EditorShortcutAction::ZoomIn, EditorShortcutAction::ZoomOut,
          EditorShortcutAction::ZoomReset}) {
        for (const EditorShortcutCombo& combo : editor_shortcuts(action)) {
            if (!shortcut_matches(combo, key, mods)) continue;
            switch (action) {
                case EditorShortcutAction::ZoomIn:
                    return apply_zoom(state, ui, props, state.zoom * kEditorZoomStep);
                case EditorShortcutAction::ZoomOut:
                    return apply_zoom(state, ui, props, state.zoom / kEditorZoomStep);
                case EditorShortcutAction::ZoomReset:
                    return apply_zoom(state, ui, props, 1.0f);
            }
        }
    }
    return false;
}

void touch_impl(Ui& ui, const CodeEditorProps& props, EditorState& state, bool edited) {
    publish_cursor_position(props.name, state);
    ui.state().set_string(props.name + "::rev",
                          std::to_string(state.buffer.revision()) + ":" +
                              std::to_string(state.selection.focus));
    if (edited && props.on_change) props.on_change(state.buffer.text());
}

void move_and_touch(Ui& ui, const CodeEditorProps& props, EditorState& state, Motion kind,
                    bool extend) {
    apply_motion(state.buffer, state.selection, state.motion, kind, extend, 40);
    touch_impl(ui, props, state, false);
}

void replace_selection(Ui& ui, const CodeEditorProps& props, EditorState& state,
                       const std::string& inserted) {
    const uint32_t start = state.selection.start();
    const uint32_t len = state.selection.end() - start;
    EditRecord record = state.buffer.replace(start, len, inserted);
    state.undo.push(record);
    state.selection.collapse(record.pos + uint32_t(inserted.size()));
    state.motion.goal_valid = false;
    touch_impl(ui, props, state, true);
}

std::string encode_utf8(unsigned int cp) {
    std::string out;
    if (cp < 0x80) {
        out += static_cast<char>(cp);
    } else if (cp < 0x800) {
        out += static_cast<char>(0xC0 | (cp >> 6));
        out += static_cast<char>(0x80 | (cp & 0x3F));
    } else if (cp < 0x10000) {
        out += static_cast<char>(0xE0 | (cp >> 12));
        out += static_cast<char>(0x80 | ((cp >> 6) & 0x3F));
        out += static_cast<char>(0x80 | (cp & 0x3F));
    } else {
        out += static_cast<char>(0xF0 | (cp >> 18));
        out += static_cast<char>(0x80 | ((cp >> 12) & 0x3F));
        out += static_cast<char>(0x80 | ((cp >> 6) & 0x3F));
        out += static_cast<char>(0x80 | (cp & 0x3F));
    }
    return out;
}

std::string indent_of(const std::string& line) {
    size_t i = 0;
    while (i < line.size() && (line[i] == ' ' || line[i] == '\t')) ++i;
    return line.substr(0, i);
}

bool erase_backward(Ui& ui, const CodeEditorProps& props, EditorState& state) {
    if (state.selection.has_range()) {
        replace_selection(ui, props, state, "");
        return true;
    }
    // Backspace between an auto-pair's open and close removes both.
    if (auto span = state.autopair.pair_around(state.buffer, state.selection)) {
        const uint32_t caret = state.selection.caret();
        const uint32_t open_len = span->open_len;
        EditRecord record = state.buffer.erase(caret - open_len, open_len + span->close_len);
        state.undo.push(record);
        state.selection.collapse(caret - open_len);
        state.motion.goal_valid = false;
        touch_impl(ui, props, state, true);
        return true;
    }
    const uint32_t caret = state.selection.caret();
    if (caret == 0) return true;
    const uint32_t prev = utf8_prev_offset(state.buffer.text(), caret);
    EditRecord record = state.buffer.erase(prev, caret - prev);
    state.undo.push(record);
    state.selection.collapse(prev);
    state.motion.goal_valid = false;
    touch_impl(ui, props, state, true);
    return true;
}

bool erase_forward(Ui& ui, const CodeEditorProps& props, EditorState& state) {
    if (state.selection.has_range()) {
        replace_selection(ui, props, state, "");
        return true;
    }
    const uint32_t caret = state.selection.caret();
    const std::string& text = state.buffer.text();
    if (caret >= text.size()) return true;
    const uint32_t next = utf8_next_offset(text, caret);
    EditRecord record = state.buffer.erase(caret, next - caret);
    state.undo.push(record);
    state.selection.collapse(caret);
    state.motion.goal_valid = false;
    touch_impl(ui, props, state, true);
    return true;
}

} // namespace

void touch(Ui& ui, const CodeEditorProps& props, EditorState& state, bool edited) {
    touch_impl(ui, props, state, edited);
}

bool handle_key(EditorState& state, Ui& ui, const CodeEditorProps& props,
                int key, int action, int mods) {
    if (action != GLFW_PRESS && action != GLFW_REPEAT) return false;
    if (handle_editor_shortcut(state, ui, props, key, mods)) return true;
    const bool shift = (mods & GLFW_MOD_SHIFT) != 0;
    const bool command = (mods & (GLFW_MOD_CONTROL | GLFW_MOD_SUPER)) != 0;

    if (command) {
        switch (key) {
            case GLFW_KEY_A:
                state.selection.set_range(0, state.buffer.size());
                state.motion.goal_valid = false;
                touch_impl(ui, props, state, false);
                return true;
            case GLFW_KEY_C: {
                if (state.selection.has_range()) {
                    const uint32_t start = state.selection.start();
                    ui.set_clipboard_text(
                        state.buffer.text().substr(start, state.selection.end() - start));
                }
                return true;
            }
            case GLFW_KEY_X: {
                if (props.read_only || !state.selection.has_range()) return true;
                const uint32_t start = state.selection.start();
                ui.set_clipboard_text(
                    state.buffer.text().substr(start, state.selection.end() - start));
                replace_selection(ui, props, state, "");
                return true;
            }
            case GLFW_KEY_V: {
                if (props.read_only) return true;
                const std::string clip = ui.get_clipboard_text();
                if (!clip.empty()) replace_selection(ui, props, state, clip);
                return true;
            }
            case GLFW_KEY_Z: {
                if (props.read_only) return true;
                if (shift) {
                    if (state.undo.redo(state.buffer)) {
                        state.selection.collapse(state.buffer.dirty_end());
                        touch_impl(ui, props, state, true);
                    }
                } else if (state.undo.undo(state.buffer)) {
                    state.selection.collapse(state.buffer.dirty_start());
                    touch_impl(ui, props, state, true);
                }
                return true;
            }
            case GLFW_KEY_Y: {
                if (!props.read_only && state.undo.redo(state.buffer)) {
                    state.selection.collapse(state.buffer.dirty_end());
                    touch_impl(ui, props, state, true);
                }
                return true;
            }
            case GLFW_KEY_LEFT:
                move_and_touch(ui, props, state, Motion::WordLeft, shift);
                return true;
            case GLFW_KEY_RIGHT:
                move_and_touch(ui, props, state, Motion::WordRight, shift);
                return true;
            case GLFW_KEY_HOME: {
                if (shift) state.selection.focus = 0;
                else state.selection.collapse(0);
                state.motion.goal_valid = false;
                touch_impl(ui, props, state, false);
                return true;
            }
            case GLFW_KEY_END: {
                const uint32_t target = state.buffer.size();
                if (shift) state.selection.focus = target;
                else state.selection.collapse(target);
                state.motion.goal_valid = false;
                touch_impl(ui, props, state, false);
                return true;
            }
            default:
                return true;
        }
    }

    switch (key) {
        case GLFW_KEY_LEFT:
            move_and_touch(ui, props, state, Motion::Left, shift);
            return true;
        case GLFW_KEY_RIGHT:
            move_and_touch(ui, props, state, Motion::Right, shift);
            return true;
        case GLFW_KEY_UP:
            move_and_touch(ui, props, state, Motion::Up, shift);
            return true;
        case GLFW_KEY_DOWN:
            move_and_touch(ui, props, state, Motion::Down, shift);
            return true;
        case GLFW_KEY_PAGE_UP:
            move_and_touch(ui, props, state, Motion::PageUp, shift);
            return true;
        case GLFW_KEY_PAGE_DOWN:
            move_and_touch(ui, props, state, Motion::PageDown, shift);
            return true;
        case GLFW_KEY_HOME:
            move_and_touch(ui, props, state, Motion::LineStart, shift);
            return true;
        case GLFW_KEY_END:
            move_and_touch(ui, props, state, Motion::LineEnd, shift);
            return true;
        case GLFW_KEY_BACKSPACE:
            return props.read_only ? true : erase_backward(ui, props, state);
        case GLFW_KEY_DELETE:
            return props.read_only ? true : erase_forward(ui, props, state);
        case GLFW_KEY_ENTER: {
            if (props.read_only) return true;
            const uint32_t line = state.buffer.line_of_offset(state.selection.caret());
            const std::string indent = indent_of(state.buffer.line_text(line));
            // Enter between an auto-pair expands it: opener line, new
            // indented line for the caret, closer back on its own line.
            if (auto rule = state.autopair.pair_around(state.buffer, state.selection)) {
                const uint32_t start = state.selection.start();
                const std::string unit =
                    (!indent.empty() && indent[0] == '\t') ? "\t" : "    ";
                replace_selection(ui, props, state,
                                  "\n" + indent + unit + "\n" + indent);
                state.selection.collapse(start + 1 +
                                         uint32_t(indent.size() + unit.size()));
                touch_impl(ui, props, state, false);
                return true;
            }
            replace_selection(ui, props, state, "\n" + indent);
            return true;
        }
        case GLFW_KEY_TAB: {
            if (props.read_only) return true;
            if (shift) {
                const uint32_t caret = state.selection.caret();
                const uint32_t line = state.buffer.line_of_offset(caret);
                const uint32_t start = state.buffer.line_start(line);
                const std::string text = state.buffer.line_text(line);
                uint32_t remove = 0;
                if (!text.empty() && text[0] == '\t') {
                    remove = 1;
                } else {
                    while (remove < 4 && remove < text.size() && text[remove] == ' ') ++remove;
                }
                if (remove > 0) {
                    EditRecord record = state.buffer.erase(start, remove);
                    state.undo.push(record);
                    const uint32_t pos = caret > start + remove ? caret - remove : start;
                    state.selection.collapse(pos);
                    state.motion.goal_valid = false;
                    touch_impl(ui, props, state, true);
                }
            } else {
                replace_selection(ui, props, state, "    ");
            }
            return true;
        }
        case GLFW_KEY_ESCAPE:
            state.selection.collapse(state.selection.focus);
            state.motion.goal_valid = false;
            touch_impl(ui, props, state, false);
            return true;
        default:
            return false;
    }
}

bool handle_char(EditorState& state, Ui& ui, const CodeEditorProps& props,
                 unsigned int codepoint) {
    if (codepoint == '\t') {
        if (props.read_only) return true;
        replace_selection(ui, props, state, "    ");
        return true;
    }
    if (codepoint < 32) return false;
    if (props.read_only) return true;
    const std::string typed = encode_utf8(codepoint);
    if (auto decision = state.autopair.on_typed_char(state.buffer, state.selection, typed)) {
        if (decision->kind == logic::AutopairDecision::Kind::SkipClose) {
            state.selection.collapse(state.selection.caret() + decision->skip_bytes);
            state.motion.goal_valid = false;
            touch_impl(ui, props, state, false);
            return true;
        }
        const uint32_t start = state.selection.start();
        const uint32_t len = state.selection.end() - start;
        EditRecord record = state.buffer.replace(start, len, decision->text);
        state.undo.push(record);
        state.selection.collapse(record.pos + decision->caret_after);
        state.motion.goal_valid = false;
        touch_impl(ui, props, state, true);
        return true;
    }
    replace_selection(ui, props, state, typed);
    return true;
}

void reveal_caret(Ui& ui, const CodeEditorProps& props, EditorState& state) {
    const std::string scroll_key = props.name + "::scroll";
    Frame& frame = detail::frame();
    NodeId view = kInvalidNode;
    for (NodeId i = 0; i < frame.node_count(); ++i) {
        const Node& node = frame.node(i);
        if (node.style.scroll.enabled && node.scroll_key == scroll_key) {
            view = i;
            break;
        }
    }
    if (view == kInvalidNode) return;
    Node& vp = frame.node(view);
    const float inner_h = vp.rect.h - vp.style.padding.top - vp.style.padding.bottom -
                          vp.style.border_width * 2.0f;
    const float inner_w = vp.rect.w - vp.style.padding.left - vp.style.padding.right -
                          vp.style.border_width * 2.0f;
    if (inner_h <= 0.0f && inner_w <= 0.0f) return;

    const viewport::Geometry geometry = viewport::geometry_for(ui, props, state);
    const float line_h = geometry.line_height;
    const uint32_t caret = state.selection.caret();
    const uint32_t caret_line = state.buffer.line_of_offset(caret);
    const float line = float(caret_line);

    // Vertical reveal (unchanged): keeps the caret line inside the lane and
    // derives the post-edit document height because the frame metrics predate
    // the keystroke that just grew the buffer.
    const float offset_y = ui.scroll_offset(scroll_key);
    if (inner_h > 0.0f && vp.scroll_max > 0.0f) {
        const float top = viewport::kTopPad + line * line_h;
        const float bottom = top + line_h;
        const float margin = 2.0f;
        float next = offset_y;
        if (top < offset_y + margin) {
            next = top - margin;
        } else if (bottom > offset_y + inner_h - margin) {
            next = bottom + margin - inner_h;
        }
        const float doc_height =
            viewport::kTopPad +
            (float(state.buffer.line_count()) + viewport::kBottomPadLines) * line_h;
        const float max_offset = std::max(vp.scroll_max, doc_height - inner_h);
        if (line + viewport::kBottomPadLines >= float(state.buffer.line_count())) {
            next = max_offset;
        }
        next = std::clamp(next, 0.0f, max_offset);
        if (std::fabs(next - offset_y) > 0.5f) ui.set_scroll_offset(scroll_key, next);
    }

    // Horizontal reveal: same caret-follow behaviour as the single-line input,
    // without requiring a horizontal scrollbar to be drawn. The caret keeps a
    // small margin inside the lane; Home/End/arrows/clicks/typing all arrive
    // here after changing the selection.
    if (inner_w > 0.0f) {
        const float offset_x = ui.scroll_offset_x(scroll_key);
        const uint32_t line_start = state.buffer.line_start(caret_line);
        const uint32_t caret_col = caret >= line_start ? caret - line_start : 0;
        const std::string line_text = state.buffer.line_text(caret_line);
        const float caret_in_line =
            viewport::measure_prefix(line_text, caret_col, props.size, props.font_family);
        const float caret_content_x = geometry.gutter_width + geometry.pad_x + caret_in_line;
        const float margin = 8.0f;
        // Valid horizontal offsets that keep the whole caret inside
        // [margin, inner_w - margin]. Jumping to another line resets the
        // offset to the leftmost valid value (usually 0); it only stays
        // panned when the new caret really sits beyond the viewport (nested
        // braces/indentation or a long line), in which case it pans just
        // enough to show it from the left.
        const float caret_right_at_zero = caret_content_x + 2.0f;
        const float min_offset = std::max(0.0f, caret_right_at_zero + margin - inner_w);
        const float max_offset = std::max(0.0f, caret_content_x - margin);
        const bool line_changed =
            state.reveal_line_valid && state.reveal_line != caret_line;
        state.reveal_line = caret_line;
        state.reveal_line_valid = true;
        float next_x = offset_x;
        if (line_changed) {
            next_x = min_offset;
        } else if (offset_x < min_offset) {
            next_x = min_offset;
        } else if (offset_x > max_offset) {
            next_x = max_offset;
        }

        // The frame still has the pre-edit line width; derive the new content
        // width from this line so typing at the end can pan immediately.
        const float line_width = viewport::measure_prefix(
            line_text, uint32_t(line_text.size()), props.size, props.font_family);
        const Theme& theme = Theme::current();
        const float base_radius = props.radius < 0.0f ? theme.radius_input : props.radius;
        const auto corner = [base_radius](float value) {
            return value < 0.0f ? base_radius : value;
        };
        const float right_corner =
            std::max(corner(props.radius_tr), corner(props.radius_br));
        const float doc_width =
            geometry.gutter_width + geometry.pad_x + line_width + right_corner;
        const float needed_max_x = std::max(0.0f, doc_width - inner_w);
        if (needed_max_x > vp.scroll_max_x) {
            vp.scroll_max_x = needed_max_x;
            vp.scroll_content_w = std::max(vp.scroll_content_w, inner_w + needed_max_x);
        }
        next_x = std::clamp(next_x, 0.0f, vp.scroll_max_x);
        if (std::fabs(next_x - offset_x) > 0.5f) {
            ui.set_scroll_offset_x(scroll_key, next_x);
        }
    }
}

bool point_on_scrollbar(const Element& root, const CodeEditorProps& props, float x,
                        float y) {
    const Frame& frame = detail::frame();
    const Rect rr = root.rect();
    const float px = rr.x + x;
    const float py = rr.y + y;
    const std::string scroll_key = props.name + "::scroll";
    for (NodeId i = 0; i < frame.node_count(); ++i) {
        const Node& node = frame.node(i);
        if (!node.style.scroll.enabled || node.scroll_key != scroll_key) continue;
        if (node.scrollbar_visible) {
            const Rect& t = node.scrollbar_track;
            if (px >= t.x - 2.0f && px <= t.x + t.w + 2.0f && py >= t.y - 2.0f &&
                py <= t.y + t.h + 2.0f) {
                return true;
            }
        }
        if (node.scrollbar_x_visible) {
            const Rect& t = node.scrollbar_x_track;
            if (px >= t.x - 2.0f && px <= t.x + t.w + 2.0f && py >= t.y - 2.0f &&
                py <= t.y + t.h + 2.0f) {
                return true;
            }
        }
        break;
    }
    return false;
}

void attach_pointer(Element& root, EditorState& state, Ui& ui,
                    const CodeEditorProps& props) {
    auto position_from_local = [&state, &ui, props](float x, float y) -> uint32_t {
        const viewport::Geometry geometry = viewport::geometry_for(ui, props, state);
        const float scroll_y = ui.scroll_offset(props.name + "::scroll");
        const float scroll_x = ui.scroll_offset_x(props.name + "::scroll");
        const float content_x = x - geometry.gutter_width - geometry.pad_x + scroll_x;
        const float content_y = y + scroll_y - viewport::kTopPad;
        const uint32_t total = state.buffer.line_count();
        const long line_want = long(std::floor(content_y / geometry.line_height));
        const uint32_t line = uint32_t(std::clamp(line_want, 0L, long(total) - 1));
        if (content_x <= 0.0f) return state.buffer.offset_of(line, 0);
        // Per-line stop/width cache: measuring every prefix on every
        // mouse-move made drags over long lines pay O(line) shaping probes
        // per event. The cache fills once per (revision, line, size,
        // family) and hit-testing becomes a binary search over widths.
        const uint32_t revision = state.buffer.revision();
        if (state.measure_rev != revision || state.measure_line != line ||
            state.measure_size != props.size ||
            state.measure_family != props.font_family) {
            const std::string line_text = state.buffer.line_text(line);
            state.measure_stops.assign(1, 0);
            state.measure_widths.assign(1, 0.0f);
            for (uint32_t at = 0; at < line_text.size();) {
                at = utf8_next_offset(line_text, at);
                state.measure_stops.push_back(at);
                state.measure_widths.push_back(viewport::measure_prefix(
                    line_text, at, props.size, props.font_family));
            }
            state.measure_rev = revision;
            state.measure_line = line;
            state.measure_size = props.size;
            state.measure_family = props.font_family;
        }
        const std::vector<float>& widths = state.measure_widths;
        uint32_t lo = 0;
        uint32_t hi = uint32_t(widths.size()) - 1;
        while (lo < hi) {
            const uint32_t mid = (lo + hi + 1) / 2;
            if (widths[mid] <= content_x) lo = mid;
            else hi = mid - 1;
        }
        return state.buffer.offset_of(line, state.measure_stops[lo]);
    };

    root.on_pointer_down([&state, &ui, props, position_from_local,
                          self = root](float x, float y) {
        // The scrollbar lanes are overlays on the editor surface: pressing
        // them must not place the caret or start a text selection before the
        // host begins dragging the bar.
        if (point_on_scrollbar(self, props, x, y)) return;
        if (props.on_pointer_down) props.on_pointer_down();
        if (minimap::pointer_down(ui, props, state, x, y)) return;
        const uint32_t pos = position_from_local(x, y);
        state.selection.collapse(pos);
        state.motion.goal_valid = false;
        state.pointer_dragging = true;
        input::touch(ui, props, state, false);
        reveal_caret(ui, props, state);
    });
    root.on_hover_move([&state, &ui, props, position_from_local](float x, float y) {
        if (minimap::hover_move(ui, props, state, x, y)) return;
        if (state.pointer_dragging || state.buffer.empty() || !props.on_hover_move) return;
        const uint32_t hovered = position_from_local(x, y);
        const uint32_t line = state.buffer.line_of_offset(hovered);
        const uint32_t column = state.buffer.column_of_offset(hovered);
        props.on_hover_move(EditorHoverEvent{int(line), int(column)});
    });
    root.on_pointer_move([&state, &ui, props, position_from_local](float x, float y) {
        if (minimap::pointer_move(ui, props, state, x, y)) return;
        if (!state.pointer_dragging) return;
        // Dragging past the top/bottom edge auto-scrolls so the selection
        // can extend into lines that are not built yet; without this the
        // endpoint just clamps to whatever window happens to be built.
        {
            const float margin = 28.0f;
            const std::string key = props.name + "::scroll";
            const float off = ui.scroll_offset(key);
            const float line_h = viewport::line_height_for(props.size);
            const float max_off =
                std::max(0.0f, float(state.buffer.line_count()) * line_h - ui.height());
            if (y < margin && off > 0.0f) {
                ui.set_scroll_offset(key, std::max(0.0f, off - line_h));
            } else if (y > ui.height() - margin && off < max_off) {
                ui.set_scroll_offset(key, std::min(max_off, off + line_h));
            }
        }
        const uint32_t pos = position_from_local(x, y);
        // Mouse motion inside the same character changes nothing: skip the
        // touch so the host does not rebuild the whole tree for it.
        if (pos == state.selection.focus) return;
        state.selection.focus = pos;
        input::touch(ui, props, state, false);
    });
    root.on_pointer_up([&state, &ui, props](float, float) {
        if (minimap::pointer_up(ui, props, state)) return;
        state.pointer_dragging = false;
        input::touch(ui, props, state, false);
    });

    // Right click becomes a host-owned menu. The editor places the caret when
    // the click is outside the current selection (the usual IDE behaviour),
    // focuses itself and hands the window-space point plus the enabled flags
    // to the app's global context menu. Without a callback the event keeps
    // bubbling to whatever menu the host installed on the root.
    if (props.on_context_menu) {
        Element self = root;
        root.on_right_click([&state, &ui, props, position_from_local, self](
                                float x, float y) {
            const uint32_t pos = position_from_local(x, y);
            if (!state.selection.has_range() || pos < state.selection.start() ||
                pos > state.selection.end()) {
                state.selection.collapse(pos);
                state.motion.goal_valid = false;
            }
            input::touch(ui, props, state, false);
            ui.request_focus(props.name);

            EditorContextMenuRequest request;
            request.editor = props.name;
            const Rect box = self.rect();
            request.x = box.x + x;
            request.y = box.y + y;
            request.has_selection = state.selection.has_range();
            request.can_undo = state.undo.can_undo() && !props.read_only;
            request.can_redo = state.undo.can_redo() && !props.read_only;
            request.read_only = props.read_only;
            props.on_context_menu(ui, request);
        });
    }
}

} // namespace bamboo::code_editor::ui::input
