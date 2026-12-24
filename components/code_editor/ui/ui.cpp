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

#include "CodeEditorUi.hpp"

#include "../logic/decorations/registry.hpp"
#include "../logic/editor_state.hpp"
#include "diff/diff_ui.hpp"
#include "input/commands.hpp"
#include "minimap/minimap_ui.hpp"
#include "viewport/viewport.hpp"

#include <bamboo/components/scroll/ScrollApi.hpp>
#include <bamboo/core/app.hpp>
#include <bamboo/ime/ImeService.hpp>
#include <bamboo/ime/ImeText.hpp>
#include <bamboo/ui/theme.hpp>

#include <algorithm>
#include <cmath>
#include <string_view>

namespace bamboo::code_editor::ui {

namespace {

using namespace logic;

// Copies the editor props without the document text. `value` can be
// megabytes on large files and is consumed once by sync_host_value(); every
// callback stored in the frame would otherwise retain a full copy of it.
CodeEditorProps copy_props_without_value(const CodeEditorProps& in) {
    CodeEditorProps out;
    out.name = in.name;
    out.size = in.size;
    out.syntax = in.syntax;
    out.read_only = in.read_only;
    out.font_family = in.font_family;
    out.syntax_provider = in.syntax_provider;
    out.on_change = in.on_change;
    out.on_hover_move = in.on_hover_move;
    out.on_hover_leave = in.on_hover_leave;
    out.on_pointer_down = in.on_pointer_down;
    out.on_context_menu = in.on_context_menu;
    out.auto_pair = in.auto_pair;
    out.ime_enabled = in.ime_enabled;
    out.selectable = in.selectable;
    out.selection_bezier = in.selection_bezier;
    out.radius = in.radius;
    out.radius_tl = in.radius_tl;
    out.radius_tr = in.radius_tr;
    out.radius_br = in.radius_br;
    out.radius_bl = in.radius_bl;
    out.scroll = in.scroll;
    out.minimap = in.minimap;
    out.whitespace = in.whitespace;
    out.caret_animation = in.caret_animation;
    out.caret_line_animation = in.caret_line_animation;
    return out;
}

void sync_host_value(EditorState& state, std::string_view host_value) {
    if (!state.has_synced) {
        state.buffer.set_text(std::string(host_value));
        state.selection.collapse(0);
        state.synced_value.assign(host_value);
        state.has_synced = true;
        return;
    }
    // The host loaded new content only when the buffer is not carrying user
    // edits (buffer still equals the last accepted host value).
    if (host_value != state.synced_value && state.buffer.text() == state.synced_value) {
        state.buffer.set_text(std::string(host_value));
        state.selection.collapse(0);
        state.undo.clear();
        state.motion.goal_valid = false;
        state.synced_value.assign(host_value);
        // Reloading a document is a jump, not a caret move: do not slide.
        state.caret_anim_valid = false;
    }
}

} // namespace

Element build(Ui& ui, const CodeEditorProps& props_in) {
    CodeEditorProps props = copy_props_without_value(props_in);
    if (props.name.empty()) props.name = "code_editor";
    EditorState& state = editor_state_for(props.name);
    sync_host_value(state, props_in.value);
    publish_cursor_position(props.name, state);
    // Zoom scales the host's base size for everything built below (lines,
    // gutter, hit-testing, virtual row height); last_font_size tracks the
    // effective size so reveal/zoom math stays in built pixels.
    if (props.size > 0.0f) props.size *= state.zoom;
    state.last_font_size = props.size;
    // The editor always renders in a mono font by default: an explicit props
    // family wins, otherwise the engine-wide editor default applies (the
    // embedded Obel Mono chain unless the host changed it via the API).
    props.font_family = resolve_editor_font_family(props.font_family, state);
    state.effective_font_family = props.font_family;
    state.props_read_only = props.read_only;
    if (state.read_only_override) props.read_only = *state.read_only_override;
    state.read_only = props.read_only || state.diff != nullptr;
    if (state.diff) return ui::diff::build(ui, props, state);
    if (state.selection_bezier_override)
        props.selection_bezier = *state.selection_bezier_override;
    state.effective_selection_bezier = props.selection_bezier;
    if (state.whitespace_override) props.whitespace = *state.whitespace_override;
    state.effective_whitespace = props.whitespace;
    if (state.caret_animation_override) props.caret_animation = *state.caret_animation_override;
    if (state.caret_line_animation_override)
        props.caret_line_animation = *state.caret_line_animation_override;
    // Turning either motion on starts a fresh player: the first caret draw
    // must land on the text, not slide from wherever the caret was before.
    if (state.effective_caret_animation != props.caret_animation ||
        state.effective_caret_line_animation != props.caret_line_animation) {
        state.caret_anim_valid = false;
    }
    state.effective_caret_animation = props.caret_animation;
    state.effective_caret_line_animation = props.caret_line_animation;
    // Auto-pairing seeds from props.auto_pair until the host configures
    // rules through the public API (which marks the engine as touched).
    if (!state.autopair.user_touched()) state.autopair.set_enabled(props.auto_pair);
    // Public editor actions (context menu undo/redo/cut/paste) need the same
    // host notification path as keyboard edits and the read-only policy.
    state.on_change = props.on_change;

    if (state.syntax.provider() != props.syntax_provider || state.lang_seen != props.syntax) {
        state.syntax.set_provider(props.syntax_provider, props.syntax);
        state.provider_seen = props.syntax_provider;
        state.lang_seen = props.syntax;
        state.decorations = decorations::make_decorations(state.syntax, state.underlines);
        state.syntax_seen_revision = UINT32_MAX;
    }
    if (state.syntax.has_parser() && state.syntax.parsed_revision() != state.buffer.revision()) {
        state.syntax.on_buffer_changed(state.buffer);
        for (auto& decoration : state.decorations) {
            decoration->on_buffer_changed(state.buffer.dirty_start(),
                                          state.buffer.dirty_end());
        }
        state.syntax_seen_revision = state.buffer.revision();
    }
    // Tag completion is part of the language config (HTML-like languages),
    // not a global default: C++ must not turn `<int>` into `</int>`. Read it
    // after set_provider so the first frame already has the right policy.
    state.autopair.set_tag_pairs(state.syntax.config().tag_pairs);

    const Theme& theme = ui.theme();
    // Negative asks the theme for the input radius; 0 is square. The host can
    // pass its container radius here so the editor sits flush inside a card.
    // Each corner can override the general radius (-1 = inherit, 0 = square):
    // e.g. a tab under a breadcrumb bar has square top corners and rounded
    // bottom ones.
    const float base_radius = props.radius < 0.0f ? theme.radius_input : props.radius;
    const auto corner = [base_radius](float value) {
        return value < 0.0f ? base_radius : value;
    };
    const float radius_tl = corner(props.radius_tl);
    const float radius_tr = corner(props.radius_tr);
    const float radius_br = corner(props.radius_br);
    const float radius_bl = corner(props.radius_bl);
    auto round_editor = [&](Element& el) {
        el.rounded_tl(radius_tl).rounded_tr(radius_tr).rounded_br(radius_br).rounded_bl(radius_bl);
    };

    // Editor surface follows the SEF theme's editor background
    // (activityBarBg -> surface), independent from panel chrome surface.
    const Color editor_bg = theme.editor_bg.visible() ? theme.editor_bg : theme.surface;
    Element root = div().flex_row().size_full().bg(editor_bg);
    round_editor(root);
    root.key(props.name);
    root.on_layout([&state, &ui](Rect rect) {
        const bool changed =
            !state.editor_rect_valid ||
            std::fabs(state.editor_x - rect.x) > 0.01f ||
            std::fabs(state.editor_y - rect.y) > 0.01f ||
            std::fabs(state.editor_w - rect.w) > 0.01f ||
            std::fabs(state.editor_h - rect.h) > 0.01f;
        state.editor_x = rect.x;
        state.editor_y = rect.y;
        state.editor_w = rect.w;
        state.editor_h = rect.h;
        state.editor_rect_valid = true;
        if (changed) ui.request_repaint();
    });
    root.focusable();
    root.ime_enabled(props.ime_enabled);
    root.clip();
    input::attach_pointer(root, state, ui, props);
    root.on_hover_leave([&state, &ui, props]() {
        minimap::hover_leave(ui, state);
        if (props.on_hover_leave) props.on_hover_leave();
    });
    root.on_key([&state, &ui, props](int key, int action, int mods) {
        const bool handled = input::handle_key(state, ui, props, key, action, mods);
        if (handled) input::reveal_caret(ui, props, state);
        return handled;
    });
    root.on_char([&state, &ui, props](unsigned int codepoint) {
        const bool handled = input::handle_char(state, ui, props, codepoint);
        if (handled) input::reveal_caret(ui, props, state);
        return handled;
    });
    root.on_ime_commit([&state, &ui, props](std::string_view text) {
        if (props.read_only || !props.ime_enabled || text.empty()) return;
        const uint32_t start = state.selection.start();
        const uint32_t len = state.selection.end() - start;
        const std::string inserted(text);
        const EditRecord record = state.buffer.replace(start, len, inserted);
        state.undo.push(record);
        state.selection.collapse(start + uint32_t(inserted.size()));
        state.motion.goal_valid = false;
        input::touch(ui, props, state, true);
        input::reveal_caret(ui, props, state);
    });
    root.on_ime_delete_surrounding([&state, &ui, props](int offset_chars,
                                                       int n_chars) -> bool {
        if (props.read_only || !props.ime_enabled || n_chars <= 0) return false;
        const std::string& text = state.buffer.text();
        const uint32_t caret = std::min(state.selection.caret(), uint32_t(text.size()));
        const int caret_chars = int(ime::utf8_byte_to_char(text, caret));
        const int total_chars = int(ime::utf8_char_count(text));
        int begin_char = caret_chars + offset_chars;
        if (begin_char < 0) begin_char = 0;
        int end_char = begin_char + n_chars;
        if (end_char > total_chars) end_char = total_chars;
        if (end_char <= begin_char) return false;
        const uint32_t begin_byte = ime::utf8_char_to_byte(text, uint32_t(begin_char));
        const uint32_t end_byte = ime::utf8_char_to_byte(text, uint32_t(end_char));
        if (end_byte <= begin_byte) return false;
        const EditRecord record = state.buffer.erase(begin_byte, end_byte - begin_byte);
        state.undo.push(record);
        const uint32_t removed = end_byte - begin_byte;
        uint32_t next_caret = state.selection.focus;
        if (next_caret > end_byte) next_caret -= removed;
        else if (next_caret >= begin_byte) next_caret = begin_byte;
        state.selection.collapse(next_caret);
        state.motion.goal_valid = false;
        input::touch(ui, props, state, true);
        input::reveal_caret(ui, props, state);
        return true;
    });
    root.on_ime_reset([&ui] { ui.request_repaint(); });
    root.on_ime_cursor_rect([&state, &ui, props](float& x, float& y, float& w,
                                                 float& h) -> bool {
        if (!state.editor_rect_valid) return false;
        const uint32_t offset = std::min(state.selection.focus, state.buffer.size());
        const uint32_t line = state.buffer.line_of_offset(offset);
        const uint32_t column = state.buffer.column_of_offset(offset);
        const std::string line_text = state.buffer.line_text(line);
        const float line_height = viewport::line_height_for(state.last_font_size);
        const float scroll_y = ui.scroll_offset(props.name + "::scroll");
        const float scroll_x = ui.scroll_offset_x(props.name + "::scroll");
        x = state.editor_x + state.gutter_width + state.pad_x +
            viewport::measure_prefix(line_text, column, state.last_font_size,
                                     state.effective_font_family) -
            scroll_x;
        y = state.editor_y + viewport::kTopPad + float(line) * line_height - scroll_y;
        w = 1.0f;
        h = line_height;
        return true;
    });
    root.on_ime_surrounding_text([&state](std::string& text, uint32_t& cursor,
                                          uint32_t& anchor) -> bool {
        text = state.buffer.text();
        cursor = std::min(state.selection.focus, uint32_t(text.size()));
        anchor = std::min(state.selection.anchor, uint32_t(text.size()));
        return true;
    });

    auto [gutter, lines] = viewport::build_columns(ui, props, state, theme);
    // The gutter lives inside the scroll content so rect-shifted scrolling
    // (no rebuild) keeps numbers glued to their lines.
    // Pointer zones via BambooUI's cursor API: the code body is an I-beam,
    // the gutter forces the arrow, and the scroll viewport (whose scrollbar
    // lane is hit-tested as the viewport itself) forces the arrow too.
    // Horizontal scrolling needs the content at its natural width: the
    // viewport is a column scroll container, so align_self Start opts out of
    // cross-axis stretch and min_w 100% keeps short documents filling the
    // lane while long lines contribute their real width to scroll_max_x.
    Element content = div().flex_row().cursor(Cursor::IBeam);
    content.style().align_self = Align::Start;
    content.min_w(pct(100.0f));
    content.child(gutter);
    content.child(lines);

    // Resolve the scrollbar style: runtime override > CodeEditorProps::scroll
    // > editor default (wider + rounded). Editor-required scrolling behavior
    // (both axes, overlay bars, enabled) always stays on; everything visual
    // is BambooUI's ScrollOptions.
    ScrollOptions scroll_options =
        props.scroll ? *props.scroll : default_editor_scroll_options();
    if (state.scroll_override) scroll_options = *state.scroll_override;
    scroll_options.enabled = true;
    scroll_options.axis = ScrollAxis::Both;
    scroll_options.reserve_space = false;
    state.effective_scroll_options = scroll_options;
    state.using_default_scrollbar = !state.scroll_override && !props.scroll.has_value();

    // Minimap configuration: runtime override > props > defaults; the runtime
    // enabled toggle is a master switch layered on top.
    state.props_minimap_options =
        props.minimap ? *props.minimap : default_editor_minimap_options();
    MinimapOptions minimap_options = state.props_minimap_options;
    if (state.minimap_override) minimap_options = *state.minimap_override;
    if (state.minimap_enabled_override) {
        minimap_options.enabled = *state.minimap_enabled_override;
    }
    state.effective_minimap_options = minimap_options;

    bamboo::scroll::ScrollProps scroll;
    scroll.key = props.name + "::scroll";
    scroll.axis = scroll_options.axis;
    scroll.reserve_space = scroll_options.reserve_space;
    Element viewport_el = bamboo::scroll::build(scroll);
    viewport_el.scroll_options(scroll_options);
    viewport_el.cursor(Cursor::Arrow)
        .grow(1.0f).shrink(1.0f).min_w(px(0.0f)).full_width().bg(editor_bg);
    round_editor(viewport_el);
    viewport_el.virtualized(true)
        .virtual_row_height(viewport::line_height_for(props.size))
        .virtual_overscan_rows(float(viewport::kOverscanLines));
    viewport_el.on_scroll([&state, &ui, props](float offset_y, float offset_x,
                                               float max_y, float max_x) {
        minimap::on_viewport_scroll(ui, props, state, offset_y, offset_x, max_y,
                                    max_x);
    });
    viewport_el.child(content);
    root.child(viewport_el);

    // The minimap is a flex sibling on the right, so disabling it removes the
    // lane and the code viewport grows back to the editor's full width.
    const float layout_width = state.editor_w > 0.0f ? state.editor_w : ui.width();
    const float layout_height = state.editor_h > 0.0f ? state.editor_h : ui.height();
    Element minimap_el =
        minimap::build(ui, props, state, theme, layout_width, layout_height);
    if (minimap_el.valid()) root.child(minimap_el);

    return root;
}

} // namespace bamboo::code_editor::ui
