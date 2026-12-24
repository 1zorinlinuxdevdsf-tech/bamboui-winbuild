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

#include <algorithm>
#include <bamboo/core/app.hpp>
#include <bamboo/component/entry.hpp>
#include <bamboo/components/code_editor/CodeEditorApi.hpp>
#include <bamboo/components/scroll/ScrollApi.hpp>
#include "../logic/editor_state.hpp"
#include "../ui/viewport/viewport.hpp"
#include "../ui/CodeEditorUi.hpp"

namespace bamboo::code_editor {

namespace {

std::string_view trim_minimap_text(std::string_view text) {
    while (!text.empty() && (text.front() == ' ' || text.front() == '\t')) {
        text.remove_prefix(1);
    }
    while (!text.empty() && (text.back() == ' ' || text.back() == '\t')) {
        text.remove_suffix(1);
    }
    return text;
}

int minimap_hex_digit(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

bool minimap_parse_hex(std::string_view text, Color& out) {
    if (text.size() < 2 || text.front() != '#') return false;
    text.remove_prefix(1);
    if (text.size() != 3 && text.size() != 6 && text.size() != 8) return false;
    for (char c : text) {
        if (minimap_hex_digit(c) < 0) return false;
    }
    if (text.size() == 3) {
        out = Color{uint8_t(minimap_hex_digit(text[0]) * 17),
                    uint8_t(minimap_hex_digit(text[1]) * 17),
                    uint8_t(minimap_hex_digit(text[2]) * 17), 255};
        return true;
    }
    const auto byte = [&](size_t i) {
        return uint8_t(minimap_hex_digit(text[i]) * 16 +
                       minimap_hex_digit(text[i + 1]));
    };
    out = Color{byte(0), byte(2), byte(4),
                text.size() == 8 ? byte(6) : uint8_t(255)};
    return true;
}

Color minimap_parse_color(std::string_view text, Color fallback) {
    text = trim_minimap_text(text);
    if (text.empty()) return fallback;
    if (text == "none" || text == "transparent") return colors::transparent;
    const Theme& theme = Theme::current();
    if (text == "bg") return theme.bg;
    if (text == "surface") return theme.surface;
    if (text == "surface_alt") return theme.surface_alt;
    if (text == "fg") return theme.fg;
    if (text == "fg_muted") return theme.fg_muted;
    if (text == "border") return theme.border;
    if (text == "primary") return theme.primary;
    if (text == "primary_fg") return theme.primary_fg;
    if (text == "danger") return theme.danger;
    if (text == "success") return theme.success;
    Color parsed;
    if (minimap_parse_hex(text, parsed)) return parsed;
    return fallback;
}

void parse_minimap_props(const Props& props, MinimapOptions& out) {
    out.enabled = props.boolean("minimap", out.enabled);
    out.interactive = props.boolean("minimap_interactive", out.interactive);
    out.show_viewport = props.boolean("minimap_show_viewport", out.show_viewport);
    out.width = static_cast<float>(props.number("minimap_width", out.width));
    out.width_fraction =
        static_cast<float>(props.number("minimap_width_fraction", out.width_fraction));
    out.min_width_columns = static_cast<float>(
        props.number("minimap_min_width_columns", out.min_width_columns));
    out.max_width_columns = static_cast<float>(
        props.number("minimap_max_width_columns", out.max_width_columns));
    out.column_width =
        static_cast<float>(props.number("minimap_column_width", out.column_width));
    out.line_height =
        static_cast<float>(props.number("minimap_line_height", out.line_height));
    out.line_fill =
        static_cast<float>(props.number("minimap_line_fill", out.line_fill));
    out.min_segment_width = static_cast<float>(
        props.number("minimap_min_segment_width", out.min_segment_width));
    out.min_line_thickness = static_cast<float>(
        props.number("minimap_min_line_thickness", out.min_line_thickness));
    out.max_segments_per_line = static_cast<int>(
        props.number("minimap_max_segments_per_line", out.max_segments_per_line));
    out.tab_columns =
        static_cast<int>(props.number("minimap_tab_columns", out.tab_columns));
    out.merge_gap_columns = static_cast<int>(
        props.number("minimap_merge_gap_columns", out.merge_gap_columns));
    out.padding = static_cast<float>(props.number("minimap_padding", out.padding));
    out.opacity = static_cast<float>(props.number("minimap_opacity", out.opacity));
    out.viewport_min_height = static_cast<float>(
        props.number("minimap_viewport_min_height", out.viewport_min_height));
    out.viewport_border_width = static_cast<float>(
        props.number("minimap_viewport_border_width", out.viewport_border_width));
    out.wheel_lines =
        static_cast<float>(props.number("minimap_wheel_lines", out.wheel_lines));

    auto read_color = [&](const char* key, Color& slot) {
        const std::string text = props.string(key, "");
        if (!text.empty()) slot = minimap_parse_color(text, slot);
    };
    read_color("minimap_background", out.background);
    read_color("minimap_viewport", out.viewport_fill);
    read_color("minimap_viewport_hover", out.viewport_hover_fill);
    read_color("minimap_viewport_active", out.viewport_active_fill);
    read_color("minimap_viewport_border", out.viewport_border);
    read_color("minimap_text_color", out.text_color);
    read_color("minimap_keyword_color", out.keyword_color);
    read_color("minimap_string_color", out.string_color);
    read_color("minimap_comment_color", out.comment_color);
    read_color("minimap_number_color", out.number_color);
    read_color("minimap_type_color", out.type_color);
    read_color("minimap_punctuation_color", out.punctuation_color);
}

} // namespace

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
    logic::publish_cursor_position(name, state);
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

bool set_editor_text(Ui& ui, std::string_view name, std::string text) {
    logic::EditorState& state = logic::editor_state_for(name);
    if (state.read_only) return false;
    if (state.buffer.text() == text) return false;
    state.buffer.set_text(std::move(text));
    state.undo.clear();
    state.selection.collapse(std::min(state.selection.focus, state.buffer.size()));
    state.motion.goal_valid = false;
    notify_editor_state(ui, name, state, true);
    return true;
}

bool insert_editor_text(Ui& ui, std::string_view editor_name, std::string_view text) {
    logic::EditorState& state = logic::editor_state_for(editor_name);
    if (state.read_only || text.empty()) return false;
    return editor_replace_selection(ui, editor_name, state, text);
}

bool replace_editor_range(Ui& ui, std::string_view editor_name, uint32_t start,
                          uint32_t end, std::string_view text) {
    logic::EditorState& state = logic::editor_state_for(editor_name);
    if (state.read_only) return false;
    start = std::min(start, state.buffer.size());
    end = std::clamp(end, start, state.buffer.size());
    const std::string inserted(text);
    if (start == end && inserted.empty()) return false;
    const logic::EditRecord record = state.buffer.replace(start, end - start, inserted);
    state.undo.push(record);
    state.selection.collapse(start + uint32_t(inserted.size()));
    state.motion.goal_valid = false;
    notify_editor_state(ui, editor_name, state, true);
    return true;
}

std::optional<CaretScreenRect> caret_screen_rect(Ui& ui, std::string_view editor_name) {
    logic::EditorState& state = logic::editor_state_for(editor_name);
    if (!state.editor_rect_valid || state.buffer.empty()) return std::nullopt;
    const uint32_t offset = std::min(state.selection.focus, state.buffer.size());
    const uint32_t line = state.buffer.line_of_offset(offset);
    const uint32_t column = state.buffer.column_of_offset(offset);
    const std::string line_text = state.buffer.line_text(line);
    const float line_height = ui::viewport::line_height_for(state.last_font_size);
    const float scroll_y = ui.scroll_offset(std::string(editor_name) + "::scroll");
    const float scroll_x = ui.scroll_offset_x(std::string(editor_name) + "::scroll");
    const float x = state.editor_x + state.gutter_width + state.pad_x +
                    ui::viewport::measure_prefix(line_text, column, state.last_font_size,
                                                 state.effective_font_family) -
                    scroll_x;
    const float y = state.editor_y + ui::viewport::kTopPad + float(line) * line_height - scroll_y;
    if (y + line_height < state.editor_y || y > state.editor_y + state.editor_h) {
        return std::nullopt;
    }
    if (x < state.editor_x || x > state.editor_x + state.editor_w) return std::nullopt;
    return CaretScreenRect{x, y, line_height};
}

std::optional<EditorScreenRect> editor_screen_rect(std::string_view editor_name) {
    const logic::EditorState& state = logic::editor_state_for(editor_name);
    if (!state.editor_rect_valid) return std::nullopt;
    return EditorScreenRect{state.editor_x, state.editor_y, state.editor_w, state.editor_h};
}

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

void set_editor_read_only(Ui& ui, std::string_view editor_name, bool read_only) {
    logic::EditorState& state = logic::editor_state_for(editor_name);
    state.read_only_override = read_only;
    state.read_only = read_only || state.diff != nullptr;
    ui.request_repaint();
}

void clear_editor_read_only(Ui& ui, std::string_view editor_name) {
    logic::EditorState& state = logic::editor_state_for(editor_name);
    if (!state.read_only_override.has_value()) return;
    state.read_only_override.reset();
    state.read_only = state.props_read_only || state.diff != nullptr;
    ui.request_repaint();
}

CodeDiffFile diff_file_from_texts(const std::string& path, std::string_view before,
                                  std::string_view after, uint32_t context_lines) {
    return logic::diff::build_file_from_texts(path, before, after, context_lines);
}

std::vector<CodeDiffFile> parse_diff_patch(std::string_view patch) {
    return logic::diff::parse_patch(patch);
}

void set_editor_diff(Ui& ui, std::string_view editor_name, CodeDiff diff) {
    logic::EditorState& state = logic::editor_state_for(editor_name);
    state.diff = std::make_unique<logic::DiffState>();
    state.diff->set_document(std::move(diff));
    state.read_only = true;
    ui.request_repaint();
}

void clear_editor_diff(Ui& ui, std::string_view editor_name) {
    logic::EditorState& state = logic::editor_state_for(editor_name);
    if (!state.diff) return;
    state.diff.reset();
    state.read_only = state.read_only_override.value_or(state.props_read_only);
    ui.request_repaint();
}

bool editor_has_diff(std::string_view editor_name) {
    return logic::editor_state_for(editor_name).diff != nullptr;
}

void set_editor_diff_mode(Ui& ui, std::string_view editor_name, DiffViewMode mode) {
    logic::EditorState& state = logic::editor_state_for(editor_name);
    if (!state.diff || state.diff->mode == mode) return;
    state.diff->set_mode(mode);
    ui.request_repaint();
}

DiffViewMode editor_diff_mode(std::string_view editor_name) {
    const logic::EditorState& state = logic::editor_state_for(editor_name);
    return state.diff ? state.diff->mode : DiffViewMode::Unified;
}

DiffSummary diff_summary(const CodeDiff& diff) {
    DiffSummary out;
    out.files = uint32_t(diff.files.size());
    for (const CodeDiffFile& file : diff.files) {
        uint32_t adds = 0;
        uint32_t dels = 0;
        if (!file.hunks.empty()) {
            for (const CodeDiffHunk& hunk : file.hunks) {
                for (const CodeDiffLine& line : hunk.lines) {
                    if (line.kind == DiffLineKind::Added) ++adds;
                    else if (line.kind == DiffLineKind::Removed) ++dels;
                }
            }
        } else {
            adds = file.additions;
            dels = file.deletions;
        }
        out.additions += adds;
        out.deletions += dels;
    }
    return out;
}

DiffSummary editor_diff_summary(std::string_view editor_name) {
    const logic::EditorState& state = logic::editor_state_for(editor_name);
    DiffSummary out;
    if (!state.diff) return out;
    out.files = uint32_t(state.diff->files.size());
    for (const logic::DiffState::FileState& file : state.diff->files) {
        out.additions += file.additions;
        out.deletions += file.deletions;
    }
    return out;
}

std::vector<DiffFileSummary> editor_diff_files(std::string_view editor_name) {
    const logic::EditorState& state = logic::editor_state_for(editor_name);
    std::vector<DiffFileSummary> out;
    if (!state.diff) return out;
    out.reserve(state.diff->files.size());
    for (const logic::DiffState::FileState& file : state.diff->files) {
        DiffFileSummary summary;
        summary.path = file.file.path;
        summary.old_path = file.file.old_path;
        summary.status = file.file.status;
        summary.additions = file.additions;
        summary.deletions = file.deletions;
        out.push_back(std::move(summary));
    }
    return out;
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

void set_editor_scroll_options(Ui& ui, std::string_view editor_name,
                               const ScrollOptions& options) {
    logic::editor_state_for(editor_name).scroll_override = options;
    ui.request_repaint();
}

void clear_editor_scroll_options(Ui& ui, std::string_view editor_name) {
    logic::EditorState& state = logic::editor_state_for(editor_name);
    if (!state.scroll_override) return;
    state.scroll_override.reset();
    ui.request_repaint();
}

ScrollOptions editor_scroll_options(std::string_view editor_name) {
    return logic::editor_state_for(editor_name).effective_scroll_options;
}

bool editor_uses_default_scrollbar(std::string_view editor_name) {
    return logic::editor_state_for(editor_name).using_default_scrollbar;
}

namespace {

MinimapOptions resolve_editor_minimap_options(const logic::EditorState& state) {
    MinimapOptions options = state.props_minimap_options;
    if (state.minimap_override) options = *state.minimap_override;
    if (state.minimap_enabled_override) options.enabled = *state.minimap_enabled_override;
    return options;
}

} // namespace

void set_editor_minimap_enabled(Ui& ui, std::string_view editor_name, bool enabled) {
    logic::EditorState& state = logic::editor_state_for(editor_name);
    state.minimap_enabled_override = enabled;
    state.effective_minimap_options = resolve_editor_minimap_options(state);
    ui.request_repaint();
}

bool editor_minimap_enabled(std::string_view editor_name) {
    return logic::editor_state_for(editor_name).effective_minimap_options.enabled;
}

void set_editor_minimap_options(Ui& ui, std::string_view editor_name,
                                const MinimapOptions& options) {
    logic::EditorState& state = logic::editor_state_for(editor_name);
    state.minimap_override = options;
    state.minimap_enabled_override.reset();
    state.effective_minimap_options = resolve_editor_minimap_options(state);
    ui.request_repaint();
}

void clear_editor_minimap_options(Ui& ui, std::string_view editor_name) {
    logic::EditorState& state = logic::editor_state_for(editor_name);
    if (!state.minimap_override && !state.minimap_enabled_override) return;
    state.minimap_override.reset();
    state.minimap_enabled_override.reset();
    state.effective_minimap_options = resolve_editor_minimap_options(state);
    ui.request_repaint();
}

MinimapOptions editor_minimap_options(std::string_view editor_name) {
    return logic::editor_state_for(editor_name).effective_minimap_options;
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

EditorCursorPosition cursor_position(std::string_view editor_name) {
    logic::EditorState& state = logic::editor_state_for(editor_name);
    return logic::compute_cursor_position(state);
}

const Signal<EditorCursorPosition>& cursor_position_signal(
    std::string_view editor_name) {
    return logic::cursor_signal_for(editor_name);
}

Element& bind_cursor_text(
    Element& target, std::string_view editor_name,
    std::function<std::string(const EditorCursorPosition&)> format) {
    const Signal<EditorCursorPosition>* signal =
        &logic::cursor_signal_for(editor_name);
    target.bind_text([signal, format = std::move(format)]() {
        return format(signal->get());
    }, {signal});
    return target;
}

bool reveal_offset(Ui& ui, std::string_view editor_name, uint32_t offset) {
    logic::EditorState& state = logic::editor_state_for(editor_name);
    if (state.buffer.empty() && offset > 0) return false;
    offset = std::min(offset, state.buffer.size());
    state.selection.collapse(offset);
    state.motion.goal_valid = false;
    logic::publish_cursor_position(editor_name, state);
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
    out.ime_enabled = props.boolean("ime_enabled", out.ime_enabled);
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
    if (!props.boolean("use_default_scrollbar", true)) {
        out.scroll = bamboo::scroll::to_options(bamboo::scroll::from_props(props));
    }
    MinimapOptions minimap = default_editor_minimap_options();
    parse_minimap_props(props, minimap);
    out.minimap = minimap;
    return code_editor::ui::build(ui, out);
}

} // namespace bamboo::code_editor::api

BAMBOO_COMPONENT_ENTRY(code_editor, bamboo::code_editor::api::build_code_editor)
