// Whitespace markers as a code-editor decoration: modes, selection scoping,
// positions and theme color. No window: the decoration is data-only.

#include <bamboo/bamboo.hpp>
#include <bamboo/components/code_editor/CodeEditorApi.hpp>
#include <bamboo/components/code_editor/CodeEditorTypes.hpp>

#include "../components/code_editor/logic/buffer/buffer.hpp"
#include "../components/code_editor/logic/movement/motions.hpp"
#include "../components/code_editor/logic/decorations/whitespace/whitespace_decoration.hpp"
#include "../components/code_editor/logic/selection/selection.hpp"
#include "../components/code_editor/logic/syntax_client/syntax_engine.hpp"
#include "../src/input/input.hpp"
#include "../src/layout/layout.hpp"

#include <cmath>
#include <cstdio>
#include <string_view>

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

    bamboo::Theme& theme() override { return theme_value; }
    bamboo::ComponentRegistry& components() override { return registry; }
    float scale() const override { return 1.0f; }
    float width() const override { return 600.0f; }
    float height() const override { return 400.0f; }
    void request_repaint() override {}
    void show_overlay(std::string, const bamboo::Props&, float, float) override {}
    void hide_overlay() override {}
};

bool has_radius(const bamboo::Frame& frame, bamboo::NodeId id, float radius) {
    const bamboo::Node& node = frame.node(id);
    if (node.style.radius.tl == radius && node.style.radius.tr == radius) return true;
    for (const bamboo::NodeId child : node.children) {
        if (has_radius(frame, child, radius)) return true;
    }
    return false;
}

bool near(float a, float b) { return std::fabs(a - b) < 1e-4f; }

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

        detail::set_frame(nullptr);
    }

    if (g_failures == 0) std::printf("all code editor tests passed\n");
    return g_failures == 0 ? 0 : 1;
}