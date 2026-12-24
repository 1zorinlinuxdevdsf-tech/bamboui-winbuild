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

// Whitespace markers as a code-editor decoration: modes, selection scoping,
// positions and theme color. No window: the decoration is data-only.

#include <bamboo/bamboo.hpp>
#include <bamboo/components/code_editor/CodeEditorApi.hpp>
#include <bamboo/components/code_editor/CodeEditorTypes.hpp>

#include "../components/code_editor/logic/buffer/buffer.hpp"
#include "../components/code_editor/logic/editor_state.hpp"
#include "../components/code_editor/logic/minimap/minimap_cache.hpp"
#include "../components/code_editor/logic/minimap/minimap_geometry.hpp"
#include "../components/code_editor/logic/minimap/minimap_palette.hpp"
#include "../components/code_editor/logic/movement/motions.hpp"
#include "../components/code_editor/logic/decorations/whitespace/whitespace_decoration.hpp"
#include "../components/code_editor/logic/selection/selection.hpp"
#include "../components/code_editor/logic/syntax_client/syntax_engine.hpp"
#include "../components/code_editor/logic/syntax_style.hpp"
#include "../components/code_editor/ui/input/commands.hpp"
#include "../components/code_editor/ui/viewport/viewport.hpp"
#include "../src/input/input.hpp"
#include "../src/layout/layout.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <map>
#include <string>
#include <string_view>
#include <vector>

namespace {

int g_failures = 0;

void check(bool ok, const char* what) {
    if (!ok) {
        ++g_failures;
        std::printf("FAIL: %s\n", what);
    }
}

} // namespace

struct TestUi final : bamboo::Ui {
    bamboo::Theme theme_value = bamboo::Theme::dark();
    bamboo::ComponentRegistry registry;
    std::map<std::string, float, std::less<>> scroll_y;
    std::map<std::string, float, std::less<>> scroll_x;
    int repaint_requests = 0;

    bamboo::Theme& theme() override { return theme_value; }
    bamboo::ComponentRegistry& components() override { return registry; }
    float scale() const override { return 1.0f; }
    float width() const override { return 600.0f; }
    float height() const override { return 400.0f; }
    float scroll_offset(std::string_view key) override {
        const auto it = scroll_y.find(key);
        return it == scroll_y.end() ? 0.0f : it->second;
    }
    float scroll_offset_x(std::string_view key) override {
        const auto it = scroll_x.find(key);
        return it == scroll_x.end() ? 0.0f : it->second;
    }
    void set_scroll_offset(std::string_view key, float y) override {
        scroll_y[std::string(key)] = y;
    }
    void set_scroll_offset_x(std::string_view key, float x) override {
        scroll_x[std::string(key)] = x;
    }
    void request_repaint() override { ++repaint_requests; }
    void show_overlay(std::string, const bamboo::Props&, float, float) override {}
    void hide_overlay() override {}
};

bamboo::NodeId find_node_by_key(const bamboo::Frame& frame, bamboo::NodeId id,
                                std::string_view key) {
    const bamboo::Node& node = frame.node(id);
    if (node.key == key) return id;
    for (const bamboo::NodeId child : node.children) {
        if (const bamboo::NodeId found = find_node_by_key(frame, child, key);
            found != bamboo::kInvalidNode) {
            return found;
        }
    }
    return bamboo::kInvalidNode;
}

bamboo::NodeId find_scroll_node(const bamboo::Frame& frame, bamboo::NodeId id,
                                std::string_view scroll_key) {
    const bamboo::Node& node = frame.node(id);
    if (node.style.scroll.enabled && node.scroll_key == scroll_key) return id;
    for (const bamboo::NodeId child : node.children) {
        if (const bamboo::NodeId found =
                find_scroll_node(frame, child, scroll_key);
            found != bamboo::kInvalidNode) {
            return found;
        }
    }
    return bamboo::kInvalidNode;
}

size_t count_nodes(const bamboo::Frame& frame, bamboo::NodeId id) {
    size_t count = 1;
    for (const bamboo::NodeId child : frame.node(id).children) {
        count += count_nodes(frame, child);
    }
    return count;
}

bool subtree_has_color(const bamboo::Frame& frame, bamboo::NodeId id,
                       bamboo::Color color) {
    const bamboo::Node& node = frame.node(id);
    if (bamboo::code_editor::logic::minimap::minimap_color_equal(node.style.bg,
                                                                 color)) {
        return true;
    }
    for (const bamboo::RectPaint& rect : node.paint_rects) {
        if (bamboo::code_editor::logic::minimap::minimap_color_equal(rect.color,
                                                                     color)) {
            return true;
        }
    }
    for (const bamboo::NodeId child : node.children) {
        if (subtree_has_color(frame, child, color)) return true;
    }
    return false;
}

bool subtree_has_opacity(const bamboo::Frame& frame, bamboo::NodeId id, float opacity) {
    if (std::fabs(frame.node(id).style.opacity - opacity) < 1e-4f) return true;
    for (const bamboo::NodeId child : frame.node(id).children) {
        if (subtree_has_opacity(frame, child, opacity)) return true;
    }
    return false;
}

std::string make_lines_doc(int lines, std::string_view payload = "int value = 42;") {
    std::string doc;
    doc.reserve(size_t(lines) * (payload.size() + 1));
    for (int i = 0; i < lines; ++i) {
        doc.append(payload);
        doc.push_back('\n');
    }
    return doc;
}

bool has_radius(const bamboo::Frame& frame, bamboo::NodeId id, float radius) {
    const bamboo::Node& node = frame.node(id);
    if (node.style.radius.tl == radius && node.style.radius.tr == radius) return true;
    for (const bamboo::NodeId child : node.children) {
        if (has_radius(frame, child, radius)) return true;
    }
    return false;
}

bool near(float a, float b) { return std::fabs(a - b) < 1e-4f; }
bool near(float a, float b, float epsilon) { return std::fabs(a - b) < epsilon; }

bool same_color(bamboo::Color a, bamboo::Color b) {
    return a.r == b.r && a.g == b.g && a.b == b.b && a.a == b.a;
}

struct DummySyntaxProvider final : bamboo::code_editor::SyntaxProvider {
    bamboo::code_editor::GrammarHandle grammar_for(std::string_view) const override {
        return {};
    }
    std::optional<std::string> query_for(std::string_view,
                                         std::string_view) const override {
        return std::nullopt;
    }
};

void count_shapes(const bamboo::Frame& frame, bamboo::NodeId id, size_t& nodes,
                  size_t& max_points, bool& saw_underline) {
    const bamboo::Node& node = frame.node(id);
    ++nodes;
    if (node.shape_paint.kind == bamboo::ShapeKind::Underline) saw_underline = true;
    max_points = std::max(max_points, node.shape_paint.points.size());
    for (const bamboo::NodeId child : node.children) {
        count_shapes(frame, child, nodes, max_points, saw_underline);
    }
}

int main() {
    using namespace bamboo;
    using namespace bamboo::code_editor;
    using namespace bamboo::code_editor::logic;

    check(whitespace_mode_from("all") == WhitespaceMode::All, "parse all");
    check(whitespace_mode_from("none") == WhitespaceMode::None, "parse none");
    check(whitespace_mode_from("selection") == WhitespaceMode::Selection, "parse selection");
    check(whitespace_mode_from("anything") == WhitespaceMode::Selection, "unknown falls to selection");
    check(whitespace_mode_name(WhitespaceMode::All) == "all", "name all");
    check(whitespace_mode_name(WhitespaceMode::Selection) == "selection", "name selection");
    check(whitespace_mode_name(WhitespaceMode::None) == "none", "name none");

    check(caret_animation_from("slide") == CaretAnimation::Slide, "parse caret slide");
    check(caret_animation_from("1") == CaretAnimation::Slide, "parse caret type 1");
    check(caret_animation_from("off") == CaretAnimation::Off, "parse caret off");
    check(caret_animation_from("anything") == CaretAnimation::Off,
          "unknown caret type falls to off");
    check(caret_animation_from_type(1) == CaretAnimation::Slide, "caret type 1 is slide");
    check(caret_animation_from_type(0) == CaretAnimation::Off, "caret type 0 is off");
    check(caret_animation_name(CaretAnimation::Slide) == "slide", "caret name slide");
    check(caret_line_animation_from("slide") == CaretLineAnimation::Slide,
          "parse caret line slide");
    check(caret_line_animation_from("1") == CaretLineAnimation::Slide,
          "parse caret line type 1");
    check(caret_line_animation_from("off") == CaretLineAnimation::Off,
          "parse caret line off");
    check(caret_line_animation_from_type(1) == CaretLineAnimation::Slide,
          "caret line type 1 is slide");
    check(caret_line_animation_name(CaretLineAnimation::Slide) == "slide",
          "caret line name slide");
    {
        EditorBuffer motion_buffer;
        motion_buffer.set_text("// a long comment line\n#include <algorithm>\n");
        Selection motion_selection;
        motion_selection.collapse(motion_buffer.offset_of(0, 12));
        MotionState motion_state;
        apply_motion(motion_buffer, motion_selection, motion_state, Motion::Down,
                     false, 40);
        check(motion_buffer.line_of_offset(motion_selection.caret()) == 1,
              "down moves to the next line");
        check(motion_buffer.column_of_offset(motion_selection.caret()) == 12,
              "down preserves the goal column");
    }

    {
        // Incremental syntax clients apply last_edit() to their old tree.
        // set_text() replaces the document wholesale, so it must invalidate
        // that edit; two edits between parses also bump the serial by two,
        // which tells the engine to fall back to a full parse.
        EditorBuffer edit_buffer;
        const uint32_t serial = edit_buffer.edit_serial();
        edit_buffer.set_text("abc");
        check(!edit_buffer.last_edit_valid(),
              "set_text invalidates the incremental edit record");
        check(edit_buffer.edit_serial() == serial + 1,
              "set_text advances the edit serial once");
        edit_buffer.insert(3, "d");
        check(edit_buffer.last_edit_valid(),
              "typing leaves a valid last edit for ts_tree_edit");
        check(edit_buffer.edit_serial() == serial + 2,
              "set_text + insert advance the edit serial by two");
    }

    EditorBuffer buffer;
    buffer.set_text("let x = 1;\n  indented\n\tTAB\n");
    SyntaxEngine syntax;
    const Theme theme = Theme::dark();
    Selection selection;

    auto measure = [](std::string_view s) { return 8.0f * float(s.size()); };
    DecorationContext ctx{buffer, syntax, theme, selection, WhitespaceMode::Selection,
                          14.0f, "monospace", measure};
    decorations::WhitespaceDecoration decoration;
    LineDecor line;

    // Selection mode, empty selection: nothing anywhere.
    selection.collapse(0);
    line = LineDecor{};
    decoration.decorate_line(1, line, ctx);
    check(line.markers.empty(), "selection mode needs a range");

    // Selection over the indented line: only its two leading spaces.
    selection.set_range(buffer.line_start(1), buffer.line_end(1));
    line = LineDecor{};
    decoration.decorate_line(0, line, ctx);
    check(line.markers.empty(), "spaces outside the selection are not marked");
    line = LineDecor{};
    decoration.decorate_line(1, line, ctx);
    check(line.markers.size() == 2, "selected spaces produce two markers");
    if (line.markers.size() == 2) {
        check(line.markers[0].x == 0.0f && line.markers[1].x == 8.0f, "markers sit on each space");
        check(line.markers[0].w == 8.0f && !line.markers[0].tab, "space marker width");
        check(line.markers[0].color.a > 0, "marker uses a visible theme color");
    }
    line = LineDecor{};
    decoration.decorate_line(2, line, ctx);
    check(line.markers.empty(), "a tab outside the selection is not marked");

    // All mode: every space/tab on every line.
    ctx.whitespace = WhitespaceMode::All;
    line = LineDecor{};
    decoration.decorate_line(0, line, ctx);
    check(line.markers.size() == 3, "all mode marks the three spaces of line 0");
    line = LineDecor{};
    decoration.decorate_line(2, line, ctx);
    check(line.markers.size() == 1 && line.markers[0].tab, "a tab becomes an arrow marker");
    check(line.markers.size() == 1 && line.markers[0].w == 8.0f, "tab marker spans its advance");

    // None mode wins over everything.
    ctx.whitespace = WhitespaceMode::None;
    line = LineDecor{};
    decoration.decorate_line(0, line, ctx);
    check(line.markers.empty(), "none mode emits nothing");

    // The decoration only reads: the buffer and selection are untouched.
    check(buffer.line_count() >= 3, "buffer still has its lines");
    check(selection.has_range(), "selection survives decoration");

    // ── Radius prop ─────────────────────────────────────────────────────────
    {
        TestUi ui;
        Frame frame;
        frame.begin(600.0f, 400.0f, 33);
        detail::set_frame(&frame);

        code_editor::CodeEditorProps props;
        props.name = "radius_test";
        props.value = "int x = 1;";
        props.radius = 14.0f;
        Element root = code_editor::build(ui, props);
        check(near(root.style().radius.tl, 14.0f) && near(root.style().radius.br, 14.0f),
              "CodeEditorProps::radius rounds the root");
        bool viewport_rounded = false;
        for (const NodeId child : frame.node(root.id()).children) {
            if (has_radius(frame, child, 14.0f)) viewport_rounded = true;
        }
        check(viewport_rounded, "the internal viewport is rounded too");

        code_editor::CodeEditorProps per_corner;
        per_corner.name = "radius_corners";
        per_corner.value = "int z = 2;";
        per_corner.radius = 12.0f;
        per_corner.radius_tl = 0.0f;
        per_corner.radius_tr = 0.0f;
        Element corners = code_editor::build(ui, per_corner);
        check(near(corners.style().radius.tl, 0.0f) &&
                  near(corners.style().radius.tr, 0.0f) &&
                  near(corners.style().radius.br, 12.0f) &&
                  near(corners.style().radius.bl, 12.0f),
              "per-corner radius overrides the general one");

        code_editor::CodeEditorProps square;
        square.name = "radius_square";
        square.value = "x";
        square.radius = 0.0f;
        Element flat = code_editor::build(ui, square);
        check(near(flat.style().radius.tl, 0.0f), "radius 0 keeps the editor square");

        code_editor::CodeEditorProps automatic;
        automatic.name = "radius_default";
        automatic.value = "y";
        Element rounded = code_editor::build(ui, automatic);
        check(near(rounded.style().radius.tl, ui.theme().radius_input),
              "negative radius uses the theme input radius");

        // ── Code editor scrollbar default + customization API ───────────────
        {
            auto find_scroll = [&](auto&& self, NodeId id) -> const ScrollOptions* {
                const Node& node = frame.node(id);
                if (node.style.scroll.enabled) return &node.style.scroll;
                for (const NodeId child : node.children) {
                    if (const ScrollOptions* found = self(self, child)) return found;
                }
                return nullptr;
            };

            code_editor::CodeEditorProps defaults;
            defaults.name = "scroll_default_style";
            defaults.value = "int a = 1;\nint b = 2;\n";
            Element default_root = code_editor::build(ui, defaults);
            const ScrollOptions* def_scroll = find_scroll(find_scroll, default_root.id());
            check(def_scroll != nullptr &&
                      near(def_scroll->width, code_editor::kEditorScrollbarWidth) &&
                      near(def_scroll->hover_width, code_editor::kEditorScrollbarHoverWidth) &&
                      near(def_scroll->radius, code_editor::kEditorScrollbarRadius) &&
                      def_scroll->enabled && def_scroll->axis == ScrollAxis::Both &&
                      !def_scroll->reserve_space,
                  "code editor uses the wider rounded BambooUI scrollbar by default");
            check(code_editor::editor_uses_default_scrollbar(defaults.name) &&
                      near(code_editor::editor_scroll_options(defaults.name).width,
                           code_editor::kEditorScrollbarWidth),
                  "code editor reports its default scrollbar options");

            code_editor::CodeEditorProps custom;
            custom.name = "scroll_custom_props";
            custom.value = "int a = 1;\n";
            ScrollOptions custom_options;
            custom_options.width = 7.0f;
            custom_options.hover_width = 9.0f;
            custom_options.radius = 3.0f;
            custom_options.thumb.opacity = 0.45f;
            custom_options.thumb.gradient =
                Gradient{rgba(0x00ff00, 255), rgba(0x0000ff, 128), 90.0f, true};
            custom_options.thumb.liquid_glass = true;
            custom_options.track.color = rgba(0x202020, 160);
            custom.scroll = custom_options;
            Element custom_root = code_editor::build(ui, custom);
            const ScrollOptions* custom_scroll =
                find_scroll(find_scroll, custom_root.id());
            check(custom_scroll != nullptr && near(custom_scroll->width, 7.0f) &&
                      near(custom_scroll->radius, 3.0f) &&
                      near(custom_scroll->thumb.opacity, 0.45f) &&
                      custom_scroll->thumb.gradient.enabled &&
                      custom_scroll->thumb.liquid_glass &&
                      custom_scroll->track.color.r == 0x20 &&
                      custom_scroll->enabled && custom_scroll->axis == ScrollAxis::Both &&
                      !custom_scroll->reserve_space,
                  "CodeEditorProps::scroll removes the default and applies BambooUI styling");
            check(!code_editor::editor_uses_default_scrollbar(custom.name),
                  "custom editor scrollbar is not reported as default");

            code_editor::CodeEditorProps runtime;
            runtime.name = "scroll_runtime_api";
            runtime.value = "int z = 3;\n";
            Element before = code_editor::build(ui, runtime);
            check(find_scroll(find_scroll, before.id()) != nullptr,
                  "runtime scrollbar editor builds a viewport");
            ScrollOptions runtime_options;
            runtime_options.width = 5.0f;
            runtime_options.hover_width = 6.0f;
            runtime_options.radius = 2.0f;
            runtime_options.thumb.color = rgba(0x123456, 255);
            runtime_options.thumb.hover_color = rgba(0xabcdef, 255);
            code_editor::set_editor_scroll_options(ui, runtime.name, runtime_options);
            Element overridden = code_editor::build(ui, runtime);
            const ScrollOptions* over_scroll = find_scroll(find_scroll, overridden.id());
            check(over_scroll != nullptr && near(over_scroll->width, 5.0f) &&
                      near(over_scroll->radius, 2.0f) &&
                      over_scroll->thumb.color.b == 0x56 &&
                      over_scroll->thumb.hover_color.r == 0xab &&
                      !code_editor::editor_uses_default_scrollbar(runtime.name),
                  "set_editor_scroll_options applies BambooUI options per editor");
            code_editor::clear_editor_scroll_options(ui, runtime.name);
            Element cleared = code_editor::build(ui, runtime);
            const ScrollOptions* clear_scroll = find_scroll(find_scroll, cleared.id());
            check(clear_scroll != nullptr &&
                      near(clear_scroll->width, code_editor::kEditorScrollbarWidth) &&
                      code_editor::editor_uses_default_scrollbar(runtime.name),
                  "clear_editor_scroll_options restores the editor default scrollbar");
        }

        // ── Host context menu + basic editor actions ───────────────────────
        {
            code_editor::CodeEditorProps props;
            props.name = "context_menu_actions";
            props.value = "abc\n";
            int menu_hits = 0;
            code_editor::EditorContextMenuRequest seen;
            props.on_context_menu =
                [&](bamboo::Ui&, const code_editor::EditorContextMenuRequest& request) {
                    ++menu_hits;
                    seen = request;
                };
            Element root = code_editor::build(ui, props);
            frame.append(frame.root(), root.id());
            bamboo::layout::compute(frame, frame.root(), 600.0f, 400.0f, 1.0f);
            const Rect box = root.rect();
            check(bamboo::input::dispatch_right_click(frame, box.x + 80.0f, box.y + 20.0f),
                  "a right click inside the editor reaches the host menu");
            check(menu_hits == 1 && seen.editor == props.name,
                  "the host menu receives the editor id and window position");
            check(seen.x >= box.x && seen.y >= box.y,
                  "the context menu point is in window space");
            check(!seen.has_selection, "a right click outside the selection collapses it");

            check(code_editor::editor_select_all(ui, props.name),
                  "select all runs through the public editor action");
            check(code_editor::editor_has_selection(props.name),
                  "select all leaves a visible selection");
            check(code_editor::editor_cut(ui, props.name), "cut removes the selection");
            check(code_editor::buffer_text(props.name).empty(), "cut empties the buffer");
            check(code_editor::editor_can_undo(props.name), "cut records an undo step");
            check(code_editor::editor_undo(ui, props.name), "undo restores the cut text");
            check(code_editor::buffer_text(props.name) == "abc\n", "undo restores the buffer");
            check(code_editor::editor_redo(ui, props.name), "redo removes the text again");
            check(code_editor::buffer_text(props.name).empty(), "redo empties the buffer");
            check(!code_editor::editor_read_only(props.name),
                  "the editor reports its writable state");
        }

        // ── Minimap: syntax mapping + geometry (data-only) ─────────────────
        {
            const Theme dark = Theme::dark();
            check(logic::syntax_role_for("keyword.function") == logic::SyntaxRole::Keyword,
                  "minimap syntax role maps keywords");
            check(logic::syntax_role_for("string.quoted") == logic::SyntaxRole::String,
                  "minimap syntax role maps strings");
            check(logic::syntax_role_for("comment.line") == logic::SyntaxRole::Comment,
                  "minimap syntax role maps comments");
            check(logic::syntax_role_for("type.builtin") == logic::SyntaxRole::Type,
                  "minimap syntax role maps types");
            check(logic::syntax_role_for("number") == logic::SyntaxRole::Number,
                  "minimap syntax role maps numbers");
            const logic::SyntaxTokenStyle keyword =
                logic::syntax_style_for("keyword.control", dark);
            check(keyword.role == logic::SyntaxRole::Keyword &&
                      keyword.color.r == dark.primary.r &&
                      keyword.color.g == dark.primary.g,
                  "syntax style colors keywords from the theme primary token");
            check(logic::syntax_style_for("comment.line", dark).italic,
                  "comments stay italic in the shared syntax style");

            MinimapOptions options = default_editor_minimap_options();
            const logic::minimap::MinimapSize auto_size =
                logic::minimap::resolve_minimap_size(options, 600.0f);
            check(auto_size.visible &&
                      near(auto_size.lane_width,
                           kEditorMinimapPadding * 2.0f +
                               std::min(600.0f * kEditorMinimapWidthFraction,
                                        kEditorMinimapMaxWidthColumns *
                                            kEditorMinimapColumnWidth)),
                  "minimap auto width follows Zed's 15%/80-column formula");
            check(!logic::minimap::resolve_minimap_size(options, 100.0f).visible,
                  "auto minimap hides below the 20-column minimum");
            options.width = 120.0f;
            check(near(logic::minimap::resolve_minimap_size(options, 100.0f).lane_width,
                       120.0f),
                  "explicit minimap width overrides auto sizing");
            options.enabled = false;
            check(!logic::minimap::resolve_minimap_size(options, 600.0f).visible,
                  "disabled minimap has no lane");

            MinimapOptions metric_options = default_editor_minimap_options();
            const float editor_line_h = 18.0f;
            const float max_scroll = 3286.0f;
            const logic::minimap::MinimapMetrics start =
                logic::minimap::compute_minimap_metrics(
                    metric_options, 400.0f, 300, 300.0f, editor_line_h, 0.0f,
                    max_scroll);
            const logic::minimap::MinimapMetrics middle =
                logic::minimap::compute_minimap_metrics(
                    metric_options, 400.0f, 300, 300.0f, editor_line_h,
                    max_scroll * 0.5f, max_scroll);
            const logic::minimap::MinimapMetrics end =
                logic::minimap::compute_minimap_metrics(
                    metric_options, 400.0f, 300, 300.0f, editor_line_h, max_scroll,
                    max_scroll);
            check(start.show_viewport && middle.show_viewport && end.show_viewport,
                  "long docs show the viewport thumb");
            check(start.minimap_scroll_top == 0.0f &&
                      middle.minimap_scroll_top > 10.0f &&
                      end.minimap_scroll_top > middle.minimap_scroll_top,
                  "minimap window scrolls with the document progress");
            check(near(end.viewport_y,
                       400.0f - end.viewport_height),
                  "viewport thumb reaches the bottom of the lane");
            check(near(logic::minimap::minimap_click_progress(
                            start, metric_options, 0.0f),
                       0.0f) &&
                      logic::minimap::minimap_click_progress(
                          start, metric_options, 390.0f) > 0.4f &&
                      near(logic::minimap::minimap_click_progress(
                               end, metric_options, 390.0f),
                           1.0f),
                  "minimap click maps y to document scroll progress");
            const float drag_delta = logic::minimap::minimap_drag_progress_delta(
                start, 40.0f, 400.0f);
            check(drag_delta > 0.0f &&
                      near(drag_delta, 40.0f / (400.0f - start.viewport_height)),
                  "minimap drag delta moves the thumb one-to-one");
            const logic::minimap::MinimapMetrics short_doc =
                logic::minimap::compute_minimap_metrics(
                    metric_options, 400.0f, 2, 400.0f, editor_line_h, 0.0f, 0.0f);
            check(!short_doc.show_viewport,
                  "short docs fit without a viewport thumb, like Zed");

            const logic::minimap::MinimapPalette palette =
                logic::minimap::resolve_minimap_palette(dark, metric_options);
            check(palette.background.r == dark.minimap_background.r &&
                      palette.background.a == dark.minimap_background.a,
                  "minimap palette derives its background from the theme token");
            MinimapOptions override_options = metric_options;
            override_options.keyword_color = rgba(0x123456, 200);
            override_options.background = rgba(0x654321, 128);
            const logic::minimap::MinimapPalette overridden =
                logic::minimap::resolve_minimap_palette(dark, override_options);
            check(overridden.role_color(logic::SyntaxRole::Keyword).r == 0x12 &&
                      overridden.background.r == 0x65,
                  "minimap palette honors explicit color overrides");
        }

        // ── Minimap cache: compact per-line data, reuse and invalidation ────
        {
            EditorBuffer cache_buffer;
            cache_buffer.set_text("  ab\n\tcd\n");
            SyntaxEngine cache_syntax;
            MinimapOptions options = default_editor_minimap_options();
            options.column_width = 2.0f;
            options.min_segment_width = 1.0f;
            logic::minimap::MinimapCache cache;
            cache.sync(cache_buffer, cache_syntax, Theme::dark(), options, 100.0f, 0,
                       2);
            const auto* line0 = cache.line(0);
            const auto* line1 = cache.line(1);
            check(line0 && line0->segments.size() == 1 &&
                      near(line0->segments[0].x, 4.0f) &&
                      near(line0->segments[0].w, 4.0f),
                  "minimap cache offsets segments by indentation columns");
            check(line1 && line1->segments.size() == 1 &&
                      near(line1->segments[0].x, 8.0f),
                  "minimap cache expands tabs to tab_columns");
            {
                EditorBuffer gap_buffer;
                gap_buffer.set_text("ab cd\nab  cd\n");
                MinimapOptions gap_options = default_editor_minimap_options();
                gap_options.column_width = 1.0f;
                gap_options.merge_gap_columns = 1;
                cache.sync(gap_buffer, cache_syntax, Theme::dark(), gap_options,
                           100.0f, 0, 2);
                const auto* merged_line = cache.line(0);
                const auto* split_line = cache.line(1);
                check(merged_line && merged_line->segments.size() == 1 &&
                          near(merged_line->segments[0].w, 5.0f) &&
                          split_line && split_line->segments.size() == 2,
                      "minimap cache merges one-column same-color gaps (LOD)");
                gap_options.merge_gap_columns = 0;
                cache.sync(gap_buffer, cache_syntax, Theme::dark(), gap_options,
                           100.0f, 0, 2);
                const auto* unmerged_line = cache.line(0);
                check(unmerged_line && unmerged_line->segments.size() == 2,
                      "minimap merge_gap_columns=0 preserves every space gap");
            }
            cache.sync(cache_buffer, cache_syntax, Theme::dark(), options, 100.0f, 0,
                       2);
            const auto stats_after_first = cache.stats();
            cache.sync(cache_buffer, cache_syntax, Theme::dark(), options, 100.0f, 0,
                       2);
            check(cache.stats().lines_built == stats_after_first.lines_built &&
                      cache.stats().cache_hits > stats_after_first.cache_hits,
                  "minimap cache reuses compact lines until an input changes");
            options.text_color = rgba(0xabcdef, 255);
            cache.sync(cache_buffer, cache_syntax, Theme::dark(), options, 100.0f, 0,
                       2);
            check(cache.stats().generation > stats_after_first.generation,
                  "minimap cache invalidates when colors change");
            const auto* recolored = cache.line(0);
            check(recolored && !recolored->segments.empty() &&
                      recolored->segments[0].color.b == 0xef,
                  "minimap cache applies updated palette colors");
            EditorBuffer huge_line_buffer;
            huge_line_buffer.set_text(std::string(200000, 'x') + "\n");
            SyntaxEngine huge_syntax;
            MinimapOptions huge_options = default_editor_minimap_options();
            huge_options.max_segments_per_line = 8;
            cache.sync(huge_line_buffer, huge_syntax, Theme::dark(), huge_options,
                       80.0f, 0, 1);
            const auto* huge_line = cache.line(0);
            check(huge_line && huge_line->segments.size() <= 8 &&
                      huge_line->segments.size() <=
                          size_t(huge_options.max_segments_per_line),
                  "minimap cache bounds segments on a 200k-column line");
            for (const auto& segment : huge_line->segments) {
                check(segment.w > 0.0f && segment.x + segment.w <= 80.0f + 1e-3f,
                      "minimap segments clamp to the lane content width");
            }
        }

        // ── Minimap: default visibility, layout, cursor and runtime API ─────
        {
            TestUi mm_ui;
            Frame mm_frame;
            uint32_t generation = 1;
            auto build_layout = [&](const code_editor::CodeEditorProps& props) {
                mm_frame.begin(600.0f, 400.0f, generation++);
                detail::set_frame(&mm_frame);
                Element root = code_editor::build(mm_ui, props);
                mm_frame.append(mm_frame.root(), root.id());
                layout::compute(mm_frame, mm_frame.root(), 600.0f, 400.0f, 1.0f);
                return root;
            };

            code_editor::CodeEditorProps props;
            props.name = "mm_default";
            props.value = make_lines_doc(220);
            props.size = 12.0f;
            Element root = build_layout(props);
            const NodeId mm = find_node_by_key(mm_frame, root.id(), "mm_default::minimap");
            check(mm != kInvalidNode, "minimap is visible by default");
            check(code_editor::editor_minimap_enabled(props.name),
                  "editor_minimap_enabled defaults to true");
            const MinimapOptions defaults =
                code_editor::default_editor_minimap_options();
            const auto default_size =
                logic::minimap::resolve_minimap_size(defaults, 600.0f);
            const Node& mm_node = mm_frame.node(mm);
            const NodeId viewport =
                find_scroll_node(mm_frame, root.id(), "mm_default::scroll");
            check(mm != kInvalidNode && viewport != kInvalidNode &&
                      near(mm_node.rect.x, 600.0f - default_size.lane_width) &&
                      near(mm_node.rect.w, default_size.lane_width) &&
                      near(mm_node.rect.h, 400.0f) &&
                      near(mm_frame.node(viewport).rect.w,
                           600.0f - default_size.lane_width),
                  "minimap occupies the right lane and shrinks the editor viewport");
            check(mm_node.style.width.unit == Length::Unit::Px &&
                      near(mm_node.style.width.value, default_size.lane_width),
                  "minimap lane exposes its configured width");
            const logic::minimap::MinimapPalette dark_palette =
                logic::minimap::resolve_minimap_palette(mm_ui.theme_value, defaults);
            check(subtree_has_color(mm_frame, mm, dark_palette.background) &&
                      subtree_has_color(mm_frame, mm, dark_palette.roles[0]) &&
                      subtree_has_color(mm_frame, mm, dark_palette.viewport),
                  "minimap paints background, themed text segments and viewport thumb");
            {
                auto& state = logic::editor_state_for(props.name);
                const NodeId batch_id = state.minimap_batch_node;
                check(batch_id != kInvalidNode &&
                          batch_id < mm_frame.node_count() &&
                          !mm_frame.node(batch_id).paint_rects.empty() &&
                          count_nodes(mm_frame, mm) <= 4,
                      "minimap paints its rows as one batched Element node");
            }
            const NodeId mm_hit = input::hit_test(
                mm_frame, mm_node.rect.x + mm_node.rect.w * 0.5f,
                mm_node.rect.y + mm_node.rect.h * 0.5f);
            check(mm_hit != kInvalidNode &&
                      input::resolve_cursor(mm_frame, mm_hit, Cursor::IBeam) ==
                          Cursor::Arrow,
                  "minimap forces the Arrow cursor over its lane");
            check(mm_frame.node(mm).on_wheel != nullptr,
                  "minimap owns wheel events over its lane");

            // Runtime disable removes the lane and reclaims the editor width.
            code_editor::set_editor_minimap_enabled(mm_ui, props.name, false);
            check(!code_editor::editor_minimap_enabled(props.name),
                  "set_editor_minimap_enabled(false) reflects in the getter");
            Element disabled_root = build_layout(props);
            check(find_node_by_key(mm_frame, disabled_root.id(),
                                   "mm_default::minimap") == kInvalidNode,
                  "disabled minimap is removed from the tree");
            const NodeId disabled_viewport =
                find_scroll_node(mm_frame, disabled_root.id(), "mm_default::scroll");
            check(disabled_viewport != kInvalidNode &&
                      near(mm_frame.node(disabled_viewport).rect.w, 600.0f),
                  "disabling the minimap reclaims the editor width");
            code_editor::set_editor_minimap_enabled(mm_ui, props.name, true);
            check(code_editor::editor_minimap_enabled(props.name),
                  "set_editor_minimap_enabled(true) re-enables the minimap");
            Element enabled_root = build_layout(props);
            check(find_node_by_key(mm_frame, enabled_root.id(),
                                   "mm_default::minimap") != kInvalidNode,
                  "re-enabled minimap is built again");

            // Runtime options override + clear restores props/defaults.
            MinimapOptions custom;
            custom.width = 150.0f;
            custom.padding = 5.0f;
            custom.opacity = 0.5f;
            custom.background = rgba(0x112233, 255);
            custom.viewport_fill = rgba(0x445566, 128);
            custom.text_color = rgba(0xabcdef, 255);
            code_editor::set_editor_minimap_options(mm_ui, props.name, custom);
            const MinimapOptions reported =
                code_editor::editor_minimap_options(props.name);
            check(near(reported.width, 150.0f) && near(reported.opacity, 0.5f),
                  "set_editor_minimap_options updates the effective options");
            Element custom_root = build_layout(props);
            const NodeId custom_mm = find_node_by_key(
                mm_frame, custom_root.id(), "mm_default::minimap");
            check(custom_mm != kInvalidNode &&
                      near(mm_frame.node(custom_mm).style.width.value, 150.0f) &&
                      near(mm_frame.node(custom_mm).style.opacity, 0.5f) &&
                      same_color(mm_frame.node(custom_mm).style.bg,
                                 custom.background) &&
                      subtree_has_color(mm_frame, custom_mm, custom.background) &&
                      subtree_has_color(mm_frame, custom_mm, custom.text_color),
                  "runtime minimap options customize width, opacity and colors");
            check(subtree_has_opacity(mm_frame, custom_mm, 0.5f),
                  "runtime minimap opacity is applied to the lane");
            const NodeId custom_viewport = find_scroll_node(
                mm_frame, custom_root.id(), "mm_default::scroll");
            check(custom_viewport != kInvalidNode &&
                      near(mm_frame.node(custom_viewport).rect.w, 450.0f),
                  "custom minimap width reserves the matching editor margin");
            code_editor::clear_editor_minimap_options(mm_ui, props.name);
            Element cleared_root = build_layout(props);
            const NodeId cleared_mm = find_node_by_key(
                mm_frame, cleared_root.id(), "mm_default::minimap");
            check(cleared_mm != kInvalidNode &&
                      near(mm_frame.node(cleared_mm).style.width.value,
                           default_size.lane_width) &&
                      code_editor::editor_minimap_enabled(props.name),
                  "clear_editor_minimap_options restores the default minimap");

            // Props disable + runtime override + clear back to props.
            code_editor::CodeEditorProps props_disabled = props;
            props_disabled.name = "mm_props_disabled";
            props_disabled.minimap = defaults;
            props_disabled.minimap->enabled = false;
            Element prop_off_root = build_layout(props_disabled);
            check(find_node_by_key(mm_frame, prop_off_root.id(),
                                   "mm_props_disabled::minimap") == kInvalidNode &&
                      !code_editor::editor_minimap_enabled(props_disabled.name),
                  "CodeEditorProps::minimap.enabled=false disables the minimap");
            code_editor::set_editor_minimap_enabled(mm_ui, props_disabled.name, true);
            Element prop_on_root = build_layout(props_disabled);
            check(find_node_by_key(mm_frame, prop_on_root.id(),
                                   "mm_props_disabled::minimap") != kInvalidNode,
                  "runtime enable overrides a disabled props minimap");
            code_editor::clear_editor_minimap_options(mm_ui, props_disabled.name);
            Element prop_off_again = build_layout(props_disabled);
            check(find_node_by_key(mm_frame, prop_off_again.id(),
                                   "mm_props_disabled::minimap") == kInvalidNode &&
                      !code_editor::editor_minimap_enabled(props_disabled.name),
                  "clearing runtime overrides returns to the disabled props state");

            // Props options customization (geometry, colors, size).
            code_editor::CodeEditorProps props_custom;
            props_custom.name = "mm_props_custom";
            props_custom.value = "  int value = 42;\n  return value;\n";
            props_custom.minimap = defaults;
            props_custom.minimap->width = 120.0f;
            props_custom.minimap->padding = 6.0f;
            props_custom.minimap->line_height = 4.0f;
            props_custom.minimap->column_width = 2.0f;
            props_custom.minimap->background = rgba(0x203040, 200);
            props_custom.minimap->viewport_fill = rgba(0x506070, 180);
            props_custom.minimap->text_color = rgba(0x01a0b0, 255);
            props_custom.minimap->opacity = 0.75f;
            Element props_custom_root = build_layout(props_custom);
            const NodeId props_mm = find_node_by_key(
                mm_frame, props_custom_root.id(), "mm_props_custom::minimap");
            bool saw_thin_segment = false;
            bool saw_padding = false;
            size_t batch_rects = 0;
            if (props_mm != kInvalidNode) {
                const Node& lane_node = mm_frame.node(props_mm);
                check(near(lane_node.rect.w, 120.0f) &&
                          near(lane_node.style.opacity, 0.75f) &&
                          same_color(lane_node.style.bg,
                                     rgba(0x203040, 200)) &&
                          subtree_has_color(mm_frame, props_mm, rgba(0x01a0b0, 255)),
                      "CodeEditorProps::minimap applies custom geometry and colors");
                const NodeId batch_id =
                    logic::editor_state_for(props_custom.name).minimap_batch_node;
                if (batch_id != kInvalidNode) {
                    const Node& batch = mm_frame.node(batch_id);
                    batch_rects = batch.paint_rects.size();
                    for (const RectPaint& rect : batch.paint_rects) {
                        if (near(rect.rect.h, 4.0f * defaults.line_fill)) {
                            saw_thin_segment = true;
                        }
                        if (rect.rect.x >= 6.0f && rect.rect.h < 4.0f) {
                            saw_padding = true;
                        }
                    }
                }
            }
            check(saw_thin_segment && saw_padding && batch_rects > 0,
                  "minimap batched segments honor custom line height, column width and padding");

            code_editor::close_editor(props.name);
            code_editor::close_editor(props_disabled.name);
            code_editor::close_editor(props_custom.name);
            detail::set_frame(&frame);
        }

        // ── Minimap: click, drag, wheel and hover interaction ───────────────
        {
            TestUi mm_ui;
            Frame mm_frame;
            code_editor::CodeEditorProps props;
            props.name = "mm_interact";
            props.value = make_lines_doc(300);
            props.size = 12.0f;
            int hover_reports = 0;
            props.on_hover_move = [&](const code_editor::EditorHoverEvent&) {
                ++hover_reports;
            };
            mm_frame.begin(600.0f, 400.0f, 1);
            detail::set_frame(&mm_frame);
            Element root = code_editor::build(mm_ui, props);
            mm_frame.append(mm_frame.root(), root.id());
            layout::compute(mm_frame, mm_frame.root(), 600.0f, 400.0f, 1.0f);
            const NodeId mm = find_node_by_key(mm_frame, root.id(),
                                               "mm_interact::minimap");
            check(mm != kInvalidNode, "interaction minimap exists");
            const Rect lane_rect = mm_frame.node(mm).rect;
            const Rect root_rect = mm_frame.node(root.id()).rect;
            const auto options = code_editor::editor_minimap_options(props.name);
            auto& state = logic::editor_state_for(props.name);
            const float line_h = ui::viewport::line_height_for(props.size);
            const uint32_t total_lines = state.buffer.line_count();
            const float max_scroll = std::max(
                0.0f, ui::viewport::kTopPad +
                          (float(total_lines) + ui::viewport::kBottomPadLines) * line_h -
                          400.0f);
            const auto base_metrics = logic::minimap::compute_minimap_metrics(
                options, lane_rect.h, total_lines, 400.0f, line_h, 0.0f, max_scroll);
            const uint32_t caret_before = code_editor::caret_offset(props.name);
            const std::string scroll_key = props.name + "::scroll";
            mm_ui.scroll_x[scroll_key] = 12.5f;

            const float click_local_y = lane_rect.h * 0.8f;
            const float click_x = lane_rect.x + lane_rect.w * 0.5f - root_rect.x;
            const float click_y = lane_rect.y + click_local_y - root_rect.y;
            const float expected_progress = logic::minimap::minimap_click_progress(
                base_metrics, options, click_local_y);
            auto down = mm_frame.node(root.id()).on_pointer_down;
            down(click_x, click_y);
            check(down != nullptr && mm_ui.scroll_offset(scroll_key) > 0.0f &&
                      near(mm_ui.scroll_offset(scroll_key),
                           expected_progress * max_scroll, 0.5f),
                  "clicking the minimap scrolls the editor to the clicked document line");
            check(code_editor::caret_offset(props.name) == caret_before &&
                      !state.pointer_dragging && state.minimap_dragging,
                  "minimap click captures the lane without moving the text caret");
            const float after_click = mm_ui.scroll_offset(scroll_key);

            const float drag_dy = -25.0f;
            auto move = mm_frame.node(root.id()).on_pointer_move;
            move(click_x, click_y + drag_dy);
            const float travel = std::max(0.0f, lane_rect.h - base_metrics.viewport_height);
            const float dragged_progress =
                std::clamp(expected_progress + (travel > 0.0f ? drag_dy / travel : 0.0f),
                           0.0f, 1.0f);
            check(mm_ui.scroll_offset(scroll_key) < after_click &&
                      near(mm_ui.scroll_offset(scroll_key),
                           dragged_progress * max_scroll, 0.5f),
                  "dragging up on the minimap scrolls the viewport proportionally");
            auto up = mm_frame.node(root.id()).on_pointer_up;
            up(click_x, click_y + drag_dy);
            check(!state.minimap_dragging && !state.pointer_dragging,
                  "releasing the pointer ends the minimap drag");
            const float after_drag = mm_ui.scroll_offset(scroll_key);

            auto wheel = mm_frame.node(mm).on_wheel;
            const bool consumed = wheel != nullptr && wheel(0.0f, -2.0f);
            const float expected_wheel = std::clamp(
                after_drag + 2.0f * line_h * options.wheel_lines, 0.0f, max_scroll);
            check(consumed && near(mm_ui.scroll_offset(scroll_key), expected_wheel, 0.5f),
                  "wheel over the minimap scrolls the editor and is consumed");
            check(near(mm_ui.scroll_offset_x(scroll_key), 12.5f),
                  "minimap interaction leaves horizontal scroll untouched");

            // Hover over the thumb sets the hovered state; over code it clears.
            const auto metrics_now = logic::minimap::compute_minimap_metrics(
                options, lane_rect.h, total_lines, 400.0f, line_h,
                mm_ui.scroll_offset(scroll_key), max_scroll);
            auto hover = mm_frame.node(root.id()).on_hover_move;
            const float thumb_center_local_y =
                metrics_now.viewport_y + metrics_now.viewport_height * 0.5f;
            hover(click_x, lane_rect.y + thumb_center_local_y - root_rect.y);
            check(state.minimap_hovering_thumb && hover_reports == 0,
                  "hovering the minimap thumb is tracked and does not report text hover");
            hover(50.0f, 50.0f);
            check(!state.minimap_hovering_thumb && hover_reports > 0,
                  "moving back into the code restores text hover reporting");

            // Non-interactive minimap consumes nothing.
            MinimapOptions still = options;
            still.interactive = false;
            code_editor::set_editor_minimap_options(mm_ui, props.name, still);
            mm_frame.begin(600.0f, 400.0f, 2);
            detail::set_frame(&mm_frame);
            Element passive_root = code_editor::build(mm_ui, props);
            mm_frame.append(mm_frame.root(), passive_root.id());
            layout::compute(mm_frame, mm_frame.root(), 600.0f, 400.0f, 1.0f);
            const NodeId passive_mm = find_node_by_key(
                mm_frame, passive_root.id(), "mm_interact::minimap");
            check(passive_mm != kInvalidNode,
                  "non-interactive minimap still paints its lane");
            const float before_passive = mm_ui.scroll_offset(scroll_key);
            const Rect passive_rect = mm_frame.node(passive_mm).rect;
            const bool passive_wheel =
                mm_frame.node(passive_mm).on_wheel &&
                mm_frame.node(passive_mm).on_wheel(0.0f, -1.0f);
            check(!passive_wheel &&
                      near(mm_ui.scroll_offset(scroll_key), before_passive),
                  "non-interactive minimap ignores wheel scrolling");
            (void)passive_rect;
            code_editor::close_editor(props.name);
            detail::set_frame(&frame);
        }

        // ── Minimap: smooth scroll follower updates existing nodes ─────────
        {
            TestUi mm_ui;
            Frame mm_frame;
            code_editor::CodeEditorProps props;
            props.name = "mm_smooth_scroll";
            props.value = make_lines_doc(300);
            props.size = 12.0f;
            mm_frame.begin(600.0f, 400.0f, 1);
            detail::set_frame(&mm_frame);
            Element root = code_editor::build(mm_ui, props);
            mm_frame.append(mm_frame.root(), root.id());
            layout::compute(mm_frame, mm_frame.root(), 600.0f, 400.0f, 1.0f);
            const NodeId viewport = find_scroll_node(
                mm_frame, root.id(), "mm_smooth_scroll::scroll");
            auto& state = logic::editor_state_for(props.name);
            check(viewport != kInvalidNode && state.minimap_thumb_node != kInvalidNode &&
                      !state.minimap_rendered_segments.empty(),
                  "smooth-scroll test minimap has a thumb and rendered segments");
            const float before_thumb_y =
                mm_frame.node(state.minimap_thumb_node).rect.y;
            const float before_segment_y = mm_frame.node(
                state.minimap_rendered_segments.front().node).rect.y;
            const int repaints_before = mm_ui.repaint_requests;
            const auto stats_before = state.minimap_cache.stats();
            layout::set_scroll_offset(mm_frame, viewport, 40.0f, 0.0f);
            check(mm_frame.node(state.minimap_thumb_node).rect.y > before_thumb_y &&
                      mm_frame.node(state.minimap_rendered_segments.front().node).rect.y <
                          before_segment_y &&
                      mm_ui.repaint_requests == repaints_before,
                  "in-place scroll follower moves minimap thumb and rows without rebuild");
            layout::set_scroll_offset(mm_frame, viewport,
                                      mm_frame.node(viewport).scroll_max, 0.0f);
            const auto stats_after = state.minimap_cache.stats();
            check(mm_ui.repaint_requests == repaints_before &&
                      state.minimap_pool_used > 0 &&
                      state.minimap_built_last <= state.buffer.line_count() &&
                      state.minimap_rendered_segments.size() == 1 &&
                      stats_after.generation == stats_before.generation &&
                      stats_after.window_prepares <= 2 &&
                      stats_after.lines_built <= 400,
                  "minimap single batch slides to the far window without rebuilding the frame");
            {
                // Rebuild the tree: the cache must retain the compact lines.
                mm_frame.begin(600.0f, 400.0f, 2);
                detail::set_frame(&mm_frame);
                Element rebuilt = code_editor::build(mm_ui, props);
                mm_frame.append(mm_frame.root(), rebuilt.id());
                layout::compute(mm_frame, mm_frame.root(), 600.0f, 400.0f, 1.0f);
                check(state.minimap_cache.stats().generation ==
                              stats_after.generation &&
                          state.minimap_cache.stats().lines_built ==
                              stats_after.lines_built,
                      "minimap cache survives a rebuild without re-rasterizing lines");
            }
            code_editor::close_editor(props.name);
            detail::set_frame(&frame);
        }

        // ── Minimap: theme switching and cache invalidation ─────────────────
        {
            TestUi mm_ui;
            Frame mm_frame;
            code_editor::CodeEditorProps props;
            props.name = "mm_theme";
            props.value = make_lines_doc(120);
            props.size = 12.0f;
            uint32_t gen = 1;
            auto build_frame = [&]() {
                mm_frame.begin(600.0f, 400.0f, gen++);
                detail::set_frame(&mm_frame);
                Element root = code_editor::build(mm_ui, props);
                mm_frame.append(mm_frame.root(), root.id());
                layout::compute(mm_frame, mm_frame.root(), 600.0f, 400.0f, 1.0f);
                return root;
            };
            Element dark_root = build_frame();
            const NodeId dark_mm = find_node_by_key(
                mm_frame, dark_root.id(), "mm_theme::minimap");
            const auto& state = logic::editor_state_for(props.name);
            const auto dark_stats = state.minimap_cache.stats();
            const logic::minimap::MinimapPalette dark_palette =
                logic::minimap::resolve_minimap_palette(
                    mm_ui.theme_value, code_editor::editor_minimap_options(props.name));
            check(subtree_has_color(mm_frame, dark_mm, dark_palette.roles[0]),
                  "minimap uses the dark theme text token");
            Element dark_again = build_frame();
            (void)dark_again;
            check(state.minimap_cache.stats().generation == dark_stats.generation &&
                      state.minimap_cache.stats().lines_built ==
                          dark_stats.lines_built &&
                      state.minimap_cache.stats().cache_hits > dark_stats.cache_hits,
                  "unchanged theme/buffer/size reuses the minimap cache");

            mm_ui.theme_value = Theme::light();
            Element light_root = build_frame();
            const NodeId light_mm = find_node_by_key(
                mm_frame, light_root.id(), "mm_theme::minimap");
            const logic::minimap::MinimapPalette light_palette =
                logic::minimap::resolve_minimap_palette(
                    mm_ui.theme_value, code_editor::editor_minimap_options(props.name));
            check(state.minimap_cache.stats().generation > dark_stats.generation &&
                      subtree_has_color(mm_frame, light_mm, light_palette.roles[0]) &&
                      !subtree_has_color(mm_frame, light_mm, dark_palette.roles[0]),
                  "switching theme recolors and rebuilds the minimap cache");
            code_editor::close_editor(props.name);
            detail::set_frame(&frame);
        }

        // ── Minimap: large-document bounded work ────────────────────────────
        {
            TestUi mm_ui;
            Frame mm_frame;
            code_editor::CodeEditorProps props;
            props.name = "mm_large";
            props.value = make_lines_doc(20000);
            props.size = 12.0f;
            const auto start_time = std::chrono::steady_clock::now();
            mm_frame.begin(600.0f, 400.0f, 1);
            detail::set_frame(&mm_frame);
            Element root = code_editor::build(mm_ui, props);
            mm_frame.append(mm_frame.root(), root.id());
            layout::compute(mm_frame, mm_frame.root(), 600.0f, 400.0f, 1.0f);
            const auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(
                                     std::chrono::steady_clock::now() - start_time)
                                     .count();
            const NodeId mm = find_node_by_key(mm_frame, root.id(),
                                               "mm_large::minimap");
            check(mm != kInvalidNode, "large document still builds the minimap");
            check(count_nodes(mm_frame, mm) < 6000,
                  "large document minimap tree is bounded to the visible window");
            check(count_nodes(mm_frame, root.id()) < 8000,
                  "large document editor tree stays bounded with minimap");
            auto& state = logic::editor_state_for(props.name);
            const auto large_stats = state.minimap_cache.stats();
            check(large_stats.cached_lines <= 400 &&
                      large_stats.lines_built <= 400,
                  "large document builds compact data only for visible minimap lines");
            check(elapsed < 3000,
                  "large document minimap build stays fast (no per-frame full shaping)");

            mm_frame.begin(600.0f, 400.0f, 2);
            detail::set_frame(&mm_frame);
            Element second = code_editor::build(mm_ui, props);
            mm_frame.append(mm_frame.root(), second.id());
            layout::compute(mm_frame, mm_frame.root(), 600.0f, 400.0f, 1.0f);
            check(state.minimap_cache.stats().generation == large_stats.generation &&
                      state.minimap_cache.stats().lines_built ==
                          large_stats.lines_built,
                  "large document rebuild reuses cached minimap line data");
            check(code_editor::insert_editor_text(mm_ui, props.name, "x"),
                  "edit large minimap buffer");
            mm_frame.begin(600.0f, 400.0f, 3);
            detail::set_frame(&mm_frame);
            Element edited = code_editor::build(mm_ui, props);
            mm_frame.append(mm_frame.root(), edited.id());
            layout::compute(mm_frame, mm_frame.root(), 600.0f, 400.0f, 1.0f);
            check(state.minimap_cache.stats().generation > large_stats.generation &&
                      state.minimap_cache.stats().lines_built <= 400,
                  "edit invalidates only the visible minimap window");

            code_editor::CodeEditorProps huge_props;
            huge_props.name = "mm_huge_line";
            huge_props.value = std::string(200000, 'x') + "\n";
            huge_props.size = 12.0f;
            mm_frame.begin(600.0f, 400.0f, 4);
            detail::set_frame(&mm_frame);
            Element huge_root = code_editor::build(mm_ui, huge_props);
            mm_frame.append(mm_frame.root(), huge_root.id());
            layout::compute(mm_frame, mm_frame.root(), 600.0f, 400.0f, 1.0f);
            const NodeId huge_mm = find_node_by_key(
                mm_frame, huge_root.id(), "mm_huge_line::minimap");
            check(huge_mm != kInvalidNode && count_nodes(mm_frame, huge_mm) < 200,
                  "200k-column line stays a tiny minimap subtree");
            code_editor::close_editor(props.name);
            code_editor::close_editor(huge_props.name);
            detail::set_frame(&frame);
        }

        // ── Minimap: component registry props ──────────────────────────────
        {
            TestUi mm_ui;
            Frame mm_frame;
            bamboo::load_components(mm_ui.registry);
            Props registry_props;
            registry_props.set("name", "mm_registry_off");
            registry_props.set("value", make_lines_doc(20));
            registry_props.set("minimap", false);
            mm_frame.begin(600.0f, 400.0f, 1);
            detail::set_frame(&mm_frame);
            Element off_root = mm_ui.registry.create("code_editor", mm_ui, registry_props);
            mm_frame.append(mm_frame.root(), off_root.id());
            layout::compute(mm_frame, mm_frame.root(), 600.0f, 400.0f, 1.0f);
            check(find_node_by_key(mm_frame, off_root.id(),
                                   "mm_registry_off::minimap") == kInvalidNode,
                  "registry prop minimap=false disables the minimap");

            Props custom_props;
            custom_props.set("name", "mm_registry_custom");
            custom_props.set("value", make_lines_doc(20));
            custom_props.set("use_default_minimap", false);
            custom_props.set("minimap_width", 90.0);
            custom_props.set("minimap_background", "#102030");
            custom_props.set("minimap_opacity", 0.8);
            custom_props.set("minimap_merge_gap_columns", 0);
            mm_frame.begin(600.0f, 400.0f, 2);
            detail::set_frame(&mm_frame);
            Element custom_root = mm_ui.registry.create("code_editor", mm_ui, custom_props);
            mm_frame.append(mm_frame.root(), custom_root.id());
            layout::compute(mm_frame, mm_frame.root(), 600.0f, 400.0f, 1.0f);
            const NodeId reg_mm = find_node_by_key(
                mm_frame, custom_root.id(), "mm_registry_custom::minimap");
            check(reg_mm != kInvalidNode &&
                      near(mm_frame.node(reg_mm).style.width.value, 90.0f) &&
                      near(mm_frame.node(reg_mm).style.opacity, 0.8f) &&
                      same_color(mm_frame.node(reg_mm).style.bg, rgb(0x102030)) &&
                      code_editor::editor_minimap_options("mm_registry_custom")
                              .merge_gap_columns == 0,
                  "registry minimap props customize width, background, opacity and LOD gaps");
            code_editor::close_editor("mm_registry_off");
            code_editor::close_editor("mm_registry_custom");
            detail::set_frame(&frame);
        }

        // ── Long diagnostic underlines cost one SDF instance ───────────────
        {
            DummySyntaxProvider provider;
            code_editor::CodeEditorProps props;
            props.name = "underline_stress";
            props.value = std::string(200000, 'x') + "\n";
            props.syntax = "dummy";
            props.syntax_provider = &provider;
            std::vector<code_editor::EditorUnderline> spans;
            code_editor::EditorUnderline wavy;
            wavy.end_column = 200000;
            wavy.color = ui.theme().danger;
            wavy.style = code_editor::UnderlineStyle::Wavy;
            spans.push_back(wavy);
            code_editor::EditorUnderline dotted = wavy;
            dotted.style = code_editor::UnderlineStyle::Dotted;
            spans.push_back(dotted);
            code_editor::set_editor_underlines(ui, props.name, std::move(spans));
            Element root = code_editor::build(ui, props);
            size_t nodes = 0;
            size_t max_points = 0;
            bool saw_underline = false;
            count_shapes(frame, root.id(), nodes, max_points, saw_underline);
            check(saw_underline, "the underline is painted with an analytic shape");
            check(max_points < 1024,
                  "a 200k-column underline does not build a giant polygon");
            check(nodes < 2000, "a 200k-column underline does not explode the tree");
            code_editor::clear_editor_underlines(ui, props.name);
        }

        // ── Horizontal scroll: intrinsic width, bar, caret auto-pan ────────
        {
            TestUi hs_ui;
            Frame hs_frame;
            code_editor::CodeEditorProps props;
            props.name = "hscroll_editor";
            props.value = std::string(240, 'x') + "\nshort\n";
            props.size = 12.0f;
            hs_frame.begin(600.0f, 400.0f, 1);
            detail::set_frame(&hs_frame);
            Element root = code_editor::build(hs_ui, props);
            hs_frame.append(hs_frame.root(), root.id());
            layout::compute(hs_frame, hs_frame.root(), 600.0f, 400.0f, 1.0f);
            const std::string key = props.name + "::scroll";
            const NodeId vp = find_scroll_node(hs_frame, root.id(), key);
            check(vp != kInvalidNode, "code editor has a scroll viewport");
            if (vp != kInvalidNode) {
                const Node& v = hs_frame.node(vp);
                check(v.scroll_max_x > 0.0f,
                      "long line gives the code editor horizontal scroll range");
                check(v.scrollbar_x_visible && v.scrollbar_x_track.w > 0.0f &&
                          v.scrollbar_x_thumb.w > 0.0f &&
                          v.scrollbar_x_thumb.w < v.scrollbar_x_track.w,
                      "horizontal scrollbar thumb and track mirror the vertical bar");
                const Rect track = v.scrollbar_x_track;
                const float hx = track.x + track.w * 0.5f;
                const float hy = track.y + track.h * 0.5f;
                check(bamboo::input::scrollbar_x_at(hs_frame, hx, hy) == vp,
                      "horizontal scrollbar lane is hit-testable");
            }

            auto& state = logic::editor_state_for(props.name);
            state.selection.collapse(240);
            code_editor::ui::input::reveal_caret(hs_ui, props, state);
            const float revealed = hs_ui.scroll_offset_x(key);
            check(revealed > 0.0f,
                  "caret reveal pans the code editor horizontally");

            // Vertical line jump returns the horizontal pan to the left
            // (the short second line fits from offset 0).
            state.selection.collapse(241);
            code_editor::ui::input::reveal_caret(hs_ui, props, state);
            check(hs_ui.scroll_offset_x(key) < 0.5f,
                  "changing lines resets the code editor horizontal pan");

            hs_frame.begin(600.0f, 400.0f, 2);
            detail::set_frame(&hs_frame);
            Element rebuilt = code_editor::build(hs_ui, props);
            hs_frame.append(hs_frame.root(), rebuilt.id());
            layout::compute(hs_frame, hs_frame.root(), 600.0f, 400.0f, 1.0f);
            check(find_scroll_node(hs_frame, rebuilt.id(), key) != kInvalidNode,
                  "editor rebuilds with the horizontal offset persisted");
            const Node& rebuilt_root = hs_frame.node(rebuilt.id());
            if (rebuilt_root.on_key) {
                rebuilt_root.on_key(268 /* GLFW_KEY_HOME */, 1 /* press */, 0);
            }
            const float after_home = hs_ui.scroll_offset_x(key);
            check(after_home < revealed && after_home <= 80.0f,
                  "Home pans the code editor horizontally back to line start");
            code_editor::close_editor(props.name);
            detail::set_frame(&frame);
        }

        // ── Horizontal extent stays fixed while vertical window changes ─────
        {
            TestUi vw_ui;
            Frame vw_frame;
            code_editor::CodeEditorProps props;
            props.name = "vwidth_stable";
            props.size = 12.0f;
            props.minimap = code_editor::MinimapOptions{};
            props.minimap->enabled = false;
            std::string text;
            for (uint32_t i = 0; i < 260; ++i) {
                if (i == 2) text += std::string(300, 'a') + "\n";
                else if (i == 200) text += std::string(420, 'b') + "\n";
                else text += "short line " + std::to_string(i) + "\n";
            }
            props.value = text;
            const std::string key = props.name + "::scroll";
            const float line_h = ui::viewport::line_height_for(props.size);
            auto metrics_at = [&](uint32_t first_line, uint32_t gen) {
                vw_ui.scroll_y[key] = float(first_line) * line_h;
                vw_frame.begin(600.0f, 400.0f, gen);
                detail::set_frame(&vw_frame);
                Element root = code_editor::build(vw_ui, props);
                vw_frame.append(vw_frame.root(), root.id());
                layout::compute(vw_frame, vw_frame.root(), 600.0f, 400.0f, 1.0f);
                const NodeId vp = find_scroll_node(vw_frame, root.id(), key);
                check(vp != kInvalidNode, "virtualized editor viewport exists");
                if (vp == kInvalidNode) return std::pair<float, float>{0.0f, 0.0f};
                const Node& n = vw_frame.node(vp);
                return std::pair<float, float>{n.scroll_max_x, n.scrollbar_x_thumb.w};
            };
            const auto top = metrics_at(0, 1);
            const auto mid = metrics_at(100, 2);
            check(top.first > 0.0f && near(top.first, mid.first, 0.01f) &&
                      near(top.second, mid.second, 0.01f),
                  "horizontal scrollbar extent stays fixed while vertical scroll swaps the built window");
            code_editor::close_editor(props.name);
            detail::set_frame(&frame);
        }

        // ── Cursor position snapshot + reactive signal ─────────────────────
        {
            TestUi cu_ui;
            Frame cu_frame;
            code_editor::CodeEditorProps props;
            props.name = "cursor_editor";
            props.value = "alpha\nbeta\n";
            props.size = 12.0f;
            cu_frame.begin(600.0f, 400.0f, 1);
            detail::set_frame(&cu_frame);
            Element root = code_editor::build(cu_ui, props);
            cu_frame.append(cu_frame.root(), root.id());
            layout::compute(cu_frame, cu_frame.root(), 600.0f, 400.0f, 1.0f);

            auto& state = logic::editor_state_for(props.name);
            code_editor::EditorCursorPosition p = code_editor::cursor_position(props.name);
            check(p.offset == 0 && p.line == 1 && p.column == 1 &&
                      p.line_index == 0 && p.column_bytes == 0 && !p.has_selection,
                  "cursor snapshot starts at 1:1 offset 0");

            const auto& signal = code_editor::cursor_position_signal(props.name);
            check(signal.get() == p, "cursor signal starts in sync with snapshot");

            state.selection.collapse(8); // "beta": b=6, e=7, t=8 -> line 2, col 3
            code_editor::ui::input::touch(cu_ui, props, state, false);
            p = code_editor::cursor_position(props.name);
            check(p.offset == 8 && p.line == 2 && p.column == 3 &&
                      p.line_index == 1 && p.column_bytes == 2,
                  "cursor snapshot maps offsets to 1-based line/column");
            check(signal.get() == p,
                  "cursor signal updates on caret movement");

            state.selection.set_range(1, 4);
            code_editor::ui::input::touch(cu_ui, props, state, false);
            p = code_editor::cursor_position(props.name);
            check(p.line == 1 && p.column == 5 && p.column_bytes == 4 &&
                      p.has_selection && p.selection_start == 1 &&
                      p.selection_end == 4,
                  "cursor snapshot exposes selection and byte coordinates");
            check(signal.get() == p && signal.get().has_selection,
                  "cursor signal updates on selection changes");

            // Multi-byte UTF-8 counts as one display column while the byte
            // column stays exact for syntax/decorations.
            code_editor::CodeEditorProps utf;
            utf.name = "cursor_utf8";
            utf.value = "a\xC3\xA9z\n";
            code_editor::build(cu_ui, utf);
            auto& utf_state = logic::editor_state_for(utf.name);
            utf_state.selection.collapse(3); // after "a" + 2-byte "é"
            code_editor::ui::input::touch(cu_ui, utf, utf_state, false);
            p = code_editor::cursor_position(utf.name);
            check(p.line == 1 && p.column == 3 && p.column_bytes == 3 &&
                      p.offset == 3,
                  "display column counts Unicode characters; byte column stays byte-based");

            // bind_cursor_text wires a live label with host-owned formatting.
            Element label = bamboo::text("");
            code_editor::bind_cursor_text(label, props.name,
                                          [](const code_editor::EditorCursorPosition& c) {
                                              return std::to_string(c.line) + ":" +
                                                     std::to_string(c.column);
                                          });
            check(!cu_frame.pending_bindings().empty(),
                  "bind_cursor_text registers a retained text binding");
            if (!cu_frame.pending_bindings().empty()) {
                const auto& binding = cu_frame.pending_bindings().back();
                check(binding.spec.kind == BindingKind::Text &&
                          binding.spec.eval_text &&
                          binding.spec.eval_text() == "1:5",
                      "bind_cursor_text formats live cursor data");
            }

            const auto* before_close = &code_editor::cursor_position_signal(props.name);
            code_editor::close_editor(props.name);
            const auto* after_close = &code_editor::cursor_position_signal(props.name);
            check(before_close == after_close,
                  "cursor signal keeps a stable pointer across close/reopen");
            code_editor::close_editor(utf.name);
            detail::set_frame(&frame);
        }

        detail::set_frame(nullptr);
    }

    if (g_failures == 0) std::printf("all code editor tests passed\n");
    return g_failures == 0 ? 0 : 1;
}