#include <algorithm>
#include <bamboo/core/app.hpp>
#include <bamboo/component/entry.hpp>
#include <bamboo/components/code_editor/CodeEditorApi.hpp>
#include "../logic/editor_state.hpp"
#include "../ui/viewport/viewport.hpp"
#include "../ui/CodeEditorUi.hpp"

namespace bamboo::code_editor {

Element build(Ui& ui, const CodeEditorProps& props) { return ui::build(ui, props); }

void set_editor_underlines(Ui& ui, std::string_view editor_name,
                           std::vector<EditorUnderline> underlines) {
    logic::EditorState& state = logic::editor_state_for(editor_name);
    const auto same = [](const EditorUnderline& a, const EditorUnderline& b) {
        return a.start_line == b.start_line && a.start_column == b.start_column &&
               a.end_line == b.end_line && a.end_column == b.end_column &&
               a.color.r == b.color.r && a.color.g == b.color.g &&
               a.color.b == b.color.b && a.color.a == b.color.a &&
               a.style == b.style && a.message == b.message;
    };
    if (state.underlines.size() == underlines.size() &&
        std::equal(state.underlines.begin(), state.underlines.end(),
                   underlines.begin(), same)) {
        return;
    }
    state.underlines = std::move(underlines);
    // The underline decoration reads this vector by reference on every build;
    // a repaint rebuilds the visible window with the new ranges.
    ui.request_repaint();
}

void clear_editor_underlines(Ui& ui, std::string_view editor_name) {
    logic::EditorState& state = logic::editor_state_for(editor_name);
    if (state.underlines.empty()) return;
    state.underlines.clear();
    ui.request_repaint();
}

std::vector<EditorUnderline> editor_underlines(std::string_view editor_name) {
    return logic::editor_state_for(editor_name).underlines;
}

std::vector<SyntaxIssue> syntax_issues(std::string_view editor_name) {
    return logic::editor_state_for(editor_name).syntax.issues();
}

std::string buffer_text(std::string_view name) {
    return logic::editor_state_for(name).buffer.text();
}

namespace {

// Mirrors ui::input::touch: bump the revision key so the next build notices
// the selection change, then let the host persist/mark the new text.
void notify_editor_state(Ui& ui, std::string_view name,
                         logic::EditorState& state, bool edited) {
    ui.state().set_string(std::string(name) + "::rev",
                          std::to_string(state.buffer.revision()) + ":" +
                              std::to_string(state.selection.focus));
    if (edited && state.on_change) state.on_change(state.buffer.text());
    ui.request_repaint();
}

bool editor_replace_selection(Ui& ui, std::string_view name,
                              logic::EditorState& state,
                              std::string_view inserted) {
    const uint32_t start = state.selection.start();
    const uint32_t len = state.selection.end() - start;
    const std::string insert(inserted);
    const logic::EditRecord record = state.buffer.replace(start, len, insert);
    state.undo.push(record);
    state.selection.collapse(start + uint32_t(insert.size()));
    state.motion.goal_valid = false;
    notify_editor_state(ui, name, state, true);
    return true;
}

} // namespace

bool editor_undo(Ui& ui, std::string_view editor_name) {
    logic::EditorState& state = logic::editor_state_for(editor_name);
    if (state.read_only || !state.undo.undo(state.buffer)) return false;
    state.selection.collapse(state.buffer.dirty_start());
    state.motion.goal_valid = false;
    notify_editor_state(ui, editor_name, state, true);
    return true;
}

bool editor_redo(Ui& ui, std::string_view editor_name) {
    logic::EditorState& state = logic::editor_state_for(editor_name);
    if (state.read_only || !state.undo.redo(state.buffer)) return false;
    state.selection.collapse(state.buffer.dirty_end());
    state.motion.goal_valid = false;
    notify_editor_state(ui, editor_name, state, true);
    return true;
}

bool editor_copy(Ui& ui, std::string_view editor_name) {
    logic::EditorState& state = logic::editor_state_for(editor_name);
    if (!state.selection.has_range()) return false;
    const uint32_t start = state.selection.start();
    ui.set_clipboard_text(
        state.buffer.text().substr(start, state.selection.end() - start));
    return true;
}

bool editor_cut(Ui& ui, std::string_view editor_name) {
    logic::EditorState& state = logic::editor_state_for(editor_name);
    if (state.read_only || !state.selection.has_range()) return false;
    if (!editor_copy(ui, editor_name)) return false;
    return editor_replace_selection(ui, editor_name, state, "");
}

bool editor_paste(Ui& ui, std::string_view editor_name) {
    logic::EditorState& state = logic::editor_state_for(editor_name);
    if (state.read_only) return false;
    const std::string clip = ui.get_clipboard_text();
    if (clip.empty()) return false;
    return editor_replace_selection(ui, editor_name, state, clip);
}

bool editor_select_all(Ui& ui, std::string_view editor_name) {
    logic::EditorState& state = logic::editor_state_for(editor_name);
    state.selection.set_range(0, state.buffer.size());
    state.motion.goal_valid = false;
    notify_editor_state(ui, editor_name, state, false);
    return true;
}

bool editor_has_selection(std::string_view editor_name) {
    return logic::editor_state_for(editor_name).selection.has_range();
}

bool editor_can_undo(std::string_view editor_name) {
    const logic::EditorState& state = logic::editor_state_for(editor_name);
    return !state.read_only && state.undo.can_undo();
}

bool editor_can_redo(std::string_view editor_name) {
    const logic::EditorState& state = logic::editor_state_for(editor_name);
    return !state.read_only && state.undo.can_redo();
}

bool editor_read_only(std::string_view editor_name) {
    return logic::editor_state_for(editor_name).read_only;
}

void close_editor(std::string_view name) { logic::erase_editor_state(name); }

void set_default_editor_font_family(std::string_view family) {
    logic::set_default_editor_font_family(family);
}

std::string default_editor_font_family() {
    return logic::default_editor_font_family();
}

void set_editor_font_family(std::string_view editor_name, std::string_view family) {
    logic::editor_state_for(editor_name).font_family_override =
        std::string(family);
}

std::string editor_font_family(std::string_view editor_name) {
    logic::EditorState& state = logic::editor_state_for(editor_name);
    if (!state.effective_font_family.empty()) return state.effective_font_family;
    return logic::resolve_editor_font_family("", state);
}

void set_editor_zoom(Ui& ui, std::string_view editor_name, float scale) {
    logic::EditorState& state = logic::editor_state_for(editor_name);
    const float clamped = logic::clamp_editor_zoom(scale);
    if (clamped == state.zoom) return;
    const float base =
        state.zoom > 0.0f ? state.last_font_size / state.zoom : state.last_font_size;
    const float ratio =
        state.last_font_size > 0.0f ? (base * clamped) / state.last_font_size : 1.0f;
    state.zoom = clamped;
    const std::string key = std::string(editor_name) + "::scroll";
    ui.set_scroll_offset(key, ui.scroll_offset(key) * ratio);
    // The new size only takes effect on the next build: mark dirty so the
    // host rebuilds immediately instead of on the next interaction.
    ui.request_repaint();
}

float editor_zoom(std::string_view editor_name) {
    return logic::editor_state_for(editor_name).zoom;
}

void zoom_editor_in(Ui& ui, std::string_view editor_name) {
    set_editor_zoom(ui, editor_name, editor_zoom(editor_name) * kEditorZoomStep);
}

void zoom_editor_out(Ui& ui, std::string_view editor_name) {
    set_editor_zoom(ui, editor_name, editor_zoom(editor_name) / kEditorZoomStep);
}

void reset_editor_zoom(Ui& ui, std::string_view editor_name) {
    set_editor_zoom(ui, editor_name, 1.0f);
}

void set_editor_selection_bezier(Ui& ui, std::string_view editor_name, bool on) {
    logic::editor_state_for(editor_name).selection_bezier_override = on;
    // Takes effect on the next build: mark dirty so the host rebuilds now.
    ui.request_repaint();
}

bool editor_selection_bezier(std::string_view editor_name) {
    return logic::editor_state_for(editor_name).effective_selection_bezier;
}

void set_editor_whitespace(Ui& ui, std::string_view editor_name, WhitespaceMode mode) {
    logic::editor_state_for(editor_name).whitespace_override = mode;
    ui.request_repaint();
}

WhitespaceMode editor_whitespace(std::string_view editor_name) {
    return logic::editor_state_for(editor_name).effective_whitespace;
}

void set_editor_caret_animation(Ui& ui, std::string_view editor_name,
                                CaretAnimation type) {
    logic::editor_state_for(editor_name).caret_animation_override = type;
    ui.request_repaint();
}

CaretAnimation editor_caret_animation(std::string_view editor_name) {
    return logic::editor_state_for(editor_name).effective_caret_animation;
}

void set_editor_caret_line_animation(Ui& ui, std::string_view editor_name,
                                     CaretLineAnimation type) {
    logic::editor_state_for(editor_name).caret_line_animation_override = type;
    ui.request_repaint();
}

CaretLineAnimation editor_caret_line_animation(std::string_view editor_name) {
    return logic::editor_state_for(editor_name).effective_caret_line_animation;
}

void set_editor_autopairs(std::string_view editor_name, std::vector<EditorAutopair> pairs) {
    std::vector<logic::AutopairRule> rules;
    rules.reserve(pairs.size());
    for (auto& pair : pairs) rules.push_back({std::move(pair.open), std::move(pair.close)});
    logic::editor_state_for(editor_name).autopair.set_rules(std::move(rules));
}

void add_editor_autopair(std::string_view editor_name, std::string open, std::string close) {
    logic::editor_state_for(editor_name).autopair.add_rule(
        {std::move(open), std::move(close)});
}

void clear_editor_autopairs(std::string_view editor_name) {
    logic::editor_state_for(editor_name).autopair.clear_rules();
}

std::vector<EditorAutopair> editor_autopairs(std::string_view editor_name) {
    std::vector<EditorAutopair> out;
    for (const auto& rule : logic::editor_state_for(editor_name).autopair.rules())
        out.push_back({rule.open, rule.close});
    return out;
}

void set_editor_autopair_enabled(std::string_view editor_name, bool on) {
    logic::editor_state_for(editor_name).autopair.set_enabled(on);
}

bool editor_autopair_enabled(std::string_view editor_name) {
    return logic::editor_state_for(editor_name).autopair.enabled();
}

void set_default_editor_zoom(float scale) { logic::set_default_editor_zoom(scale); }

float default_editor_zoom() { return logic::default_editor_zoom(); }

void set_editor_shortcuts(EditorShortcutAction action,
                          const std::vector<EditorShortcutCombo>& combos) {
    logic::set_editor_shortcuts(action, combos);
}

void add_editor_shortcut(EditorShortcutAction action, EditorShortcutCombo combo) {
    logic::add_editor_shortcut(action, combo);
}

void clear_editor_shortcuts(EditorShortcutAction action) {
    logic::clear_editor_shortcuts(action);
}

std::vector<EditorShortcutCombo> editor_shortcuts(EditorShortcutAction action) {
    return logic::editor_shortcuts(action);
}
namespace {

void ensure_parsed(logic::EditorState& state) {
    if (state.syntax.has_parser() &&
        state.syntax.parsed_revision() != state.buffer.revision()) {
        state.syntax.on_buffer_changed(state.buffer);
    }
}

} // namespace

std::vector<DocumentSymbol> document_symbols(std::string_view editor_name) {
    logic::EditorState& state = logic::editor_state_for(editor_name);
    ensure_parsed(state);
    std::vector<DocumentSymbol> out;
    for (const auto& info : state.syntax.document_symbols(state.buffer)) {
        out.push_back(DocumentSymbol{info.kind, info.name, info.start_offset, info.end_offset,
                                     info.start_line, info.end_line});
    }
    return out;
}

std::vector<BreadcrumbItem> breadcrumb_trail(std::string_view editor_name) {
    logic::EditorState& state = logic::editor_state_for(editor_name);
    ensure_parsed(state);
    const uint32_t caret = state.selection.focus;
    std::vector<const logic::SyntaxEngine::DocumentSymbolInfo*> containing;
    for (const auto& info : state.syntax.document_symbols(state.buffer)) {
        if (info.start_offset <= caret && caret <= info.end_offset) {
            containing.push_back(&info);
        }
    }
    std::sort(containing.begin(), containing.end(),
              [](const auto* a, const auto* b) {
                  return (a->end_offset - a->start_offset) >
                         (b->end_offset - b->start_offset);
              });
    std::vector<BreadcrumbItem> out;
    out.reserve(containing.size());
    for (const auto* info : containing) {
        out.push_back(BreadcrumbItem{info->kind, info->name, info->start_offset});
    }
    return out;
}

uint32_t caret_offset(std::string_view editor_name) {
    return logic::editor_state_for(editor_name).selection.focus;
}

uint32_t caret_line(std::string_view editor_name) {
    logic::EditorState& state = logic::editor_state_for(editor_name);
    return state.buffer.line_of_offset(state.selection.focus);
}

bool reveal_offset(Ui& ui, std::string_view editor_name, uint32_t offset) {
    logic::EditorState& state = logic::editor_state_for(editor_name);
    if (state.buffer.empty() && offset > 0) return false;
    offset = std::min(offset, state.buffer.size());
    state.selection.collapse(offset);
    state.motion.goal_valid = false;
    const uint32_t line = state.buffer.line_of_offset(offset);
    const float line_height = ui::viewport::line_height_for(state.last_font_size);
    const float target =
        line >= 2 ? ui::viewport::kTopPad + float(line - 2) * line_height : 0.0f;
    ui.set_scroll_offset(std::string(editor_name) + "::scroll", target);
    ui.request_focus(std::string(editor_name));
    ui.state().set_string(std::string(editor_name) + "::rev",
                          std::to_string(state.buffer.revision()) + ":" +
                              std::to_string(offset));
    return true;
}


} // namespace bamboo::code_editor

namespace bamboo::code_editor::api {

Element build_code_editor(Ui& ui, const Props& props) {
    code_editor::CodeEditorProps out;
    out.name = props.string("name", out.name);
    out.value = props.string("value", out.value);
    out.size = static_cast<float>(props.number("size", out.size));
    out.syntax = props.string("syntax", out.syntax);
    out.read_only = props.boolean("read_only", out.read_only);
    out.font_family = props.string("font_family", out.font_family);
    out.selectable = props.boolean("selectable", out.selectable);
    out.selection_bezier = props.boolean("selection_bezier", out.selection_bezier);
    out.auto_pair = props.boolean("auto_pair", out.auto_pair);
    out.whitespace = whitespace_mode_from(props.string("whitespace", "selection"));
    // The manifest declares a number (0 off, 1 slide), but hosts may also pass
    // the named form ("slide") through create(); both reach the same enum.
    const std::string caret_name = props.string("caret_animation", "");
    out.caret_animation = !caret_name.empty()
                              ? caret_animation_from(caret_name)
                              : caret_animation_from_type(
                                    static_cast<int>(props.number("caret_animation",
                                                                  double(int(out.caret_animation)))));
    const std::string caret_line_name = props.string("caret_line_animation", "");
    out.caret_line_animation =
        !caret_line_name.empty()
            ? caret_line_animation_from(caret_line_name)
            : caret_line_animation_from_type(
                  static_cast<int>(props.number("caret_line_animation",
                                                double(int(out.caret_line_animation)))));
    out.radius = static_cast<float>(props.number("radius", out.radius));
    out.radius_tl = static_cast<float>(props.number("radius_tl", out.radius_tl));
    out.radius_tr = static_cast<float>(props.number("radius_tr", out.radius_tr));
    out.radius_br = static_cast<float>(props.number("radius_br", out.radius_br));
    out.radius_bl = static_cast<float>(props.number("radius_bl", out.radius_bl));
    return code_editor::ui::build(ui, out);
}

} // namespace bamboo::code_editor::api

BAMBOO_COMPONENT_ENTRY(code_editor, bamboo::code_editor::api::build_code_editor)
