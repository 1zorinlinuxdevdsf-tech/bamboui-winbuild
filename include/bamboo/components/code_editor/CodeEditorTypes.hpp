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
#include <bamboo/ui/element.hpp>
#include <bamboo/ui/scroll.hpp>
#include <bamboo/ui/text_run.hpp>
#include <bamboo/components/code_editor/CodeSyntax.hpp>
#include <bamboo/components/code_editor/SyntaxProvider.hpp>
#include <functional>
#include <optional>
#include <string>

namespace bamboo { class Ui; }

namespace bamboo::code_editor {

// Whitespace rendering. Selection (the default) shows a dot for every space
// and an arrow for every tab inside the current selection; All shows them on
// every visible line; None turns them off. They are painted from the
// WhitespaceDecoration, never by the line painter itself.
enum class WhitespaceMode : uint8_t { None, Selection, All };

inline WhitespaceMode whitespace_mode_from(std::string_view name) {
    if (name == "all" || name == "always" || name == "on") return WhitespaceMode::All;
    if (name == "none" || name == "off" || name == "never") return WhitespaceMode::None;
    return WhitespaceMode::Selection;
}

inline std::string_view whitespace_mode_name(WhitespaceMode mode) {
    if (mode == WhitespaceMode::None) return "none";
    if (mode == WhitespaceMode::All) return "all";
    return "selection";
}

// Caret motion. Type 0 (Off, the default) paints the caret exactly at the text
// position. Type 1 (Slide) eases it between columns using the animation clip
// bound to the editor's `caret` role, so duration and curve live in
// animations/code_editor/caret.json, never here. More types can be added as
// new enum values + manifest roles without touching the painter.
enum class CaretAnimation : uint8_t {
    Off = 0,
    Slide = 1,
};

inline CaretAnimation caret_animation_from_type(int type) {
    return type == int(CaretAnimation::Slide) ? CaretAnimation::Slide
                                              : CaretAnimation::Off;
}

inline CaretAnimation caret_animation_from(std::string_view name) {
    if (name == "1" || name == "slide" || name == "smooth" || name == "on" ||
        name == "active") {
        return CaretAnimation::Slide;
    }
    return CaretAnimation::Off;
}

inline std::string_view caret_animation_name(CaretAnimation type) {
    return type == CaretAnimation::Slide ? "slide" : "off";
}

// Vertical caret motion. Independent from the column animation: type 0 (Off)
// snaps to the destination row, type 1 (Slide) eases the caret between rows
// with the clip bound to the editor's `caret_line` role. Same data rule:
// duration and curve live in animations/code_editor/caret_line.json.
enum class CaretLineAnimation : uint8_t {
    Off = 0,
    Slide = 1,
};

inline CaretLineAnimation caret_line_animation_from_type(int type) {
    return type == int(CaretLineAnimation::Slide) ? CaretLineAnimation::Slide
                                                  : CaretLineAnimation::Off;
}

inline CaretLineAnimation caret_line_animation_from(std::string_view name) {
    if (name == "1" || name == "slide" || name == "smooth" || name == "on" ||
        name == "active") {
        return CaretLineAnimation::Slide;
    }
    return CaretLineAnimation::Off;
}

inline std::string_view caret_line_animation_name(CaretLineAnimation type) {
    return type == CaretLineAnimation::Slide ? "slide" : "off";
}

// Decoration stroke drawn under a text range. Diagnostics use wavy for
// error/warning/info and dotted for hints, like VS Code/Boreal.
enum class UnderlineStyle : uint8_t { Wavy, Straight, Dotted, Double };

// One host-supplied underline. Lines and columns are 0-based and columns are
// BYTE offsets inside the line (the editor buffer and tree-sitter points agree
// on that). `message` is reserved for hover/tooltips; the painter ignores it.
struct EditorUnderline {
    uint32_t start_line = 0;
    uint32_t start_column = 0;
    uint32_t end_line = 0;
    uint32_t end_column = 0;
    Color color{};
    UnderlineStyle style = UnderlineStyle::Wavy;
    std::string message;
};

// A syntax problem found by the tree-sitter parser (ERROR / MISSING nodes).
struct SyntaxIssue {
    uint32_t start_offset = 0;
    uint32_t end_offset = 0;
    uint32_t start_line = 0;
    uint32_t start_column = 0;
    uint32_t end_line = 0;
    uint32_t end_column = 0;
    std::string message;
};

// Snapshot passed to CodeEditorProps::on_context_menu. Coordinates are
// window-space logical px, ready for a host menu; the booleans let the host
// enable rows without reaching into the editor state.
struct EditorContextMenuRequest {
    std::string editor;
    float x = 0.0f;
    float y = 0.0f;
    bool has_selection = false;
    bool can_undo = false;
    bool can_redo = false;
    bool read_only = false;
};

// Caret box in window-space logical pixels, used by completion popups.
struct CaretScreenRect {
    float x = 0.0f;
    float y = 0.0f;
    float height = 0.0f;
};

// Editor box in window-space logical pixels.
struct EditorScreenRect {
    float x = 0.0f;
    float y = 0.0f;
    float w = 0.0f;
    float h = 0.0f;
};

// Pointer over a text position. `column` is a byte column in the line.
struct EditorHoverEvent {
    int line = 0;
    int column = 0;
};

// Snapshot of the caret and selection, ready for host chrome (status bars,
// inspectors, custom indicators). The 1-based line/column pair is meant for
// humans; the 0-based/byte fields agree with the syntax and buffer APIs.
// Delivered efficiently through cursor_position_signal() and bind_cursor_text()
// so any host node can stay live without rebuilding the tree.
struct EditorCursorPosition {
    uint32_t offset = 0;          // caret byte offset in the buffer
    uint32_t line = 1;            // 1-based line for display
    uint32_t column = 1;          // 1-based Unicode-character column for display
    uint32_t line_index = 0;      // 0-based line index (caret_line)
    uint32_t column_bytes = 0;    // 0-based byte column within the line
    bool has_selection = false;
    uint32_t selection_start = 0; // selection anchor/start byte offset
    uint32_t selection_end = 0;   // selection end byte offset (exclusive)

    friend constexpr bool operator==(const EditorCursorPosition&,
                                     const EditorCursorPosition&) = default;
};

// The code editor's built-in scrollbar look: wider than BambooUI's generic
// default, with a squared body and rounded corners (NOT a capsule: radius
// stays below half the width). It still uses BambooUI's own scroll component
// and Theme scrollbar tokens; use CodeEditorProps::scroll (or
// set_editor_scroll_options()) to remove this default and customize freely.
inline constexpr float kEditorScrollbarWidth = 12.0f;
inline constexpr float kEditorScrollbarHoverWidth = 16.0f;
inline constexpr float kEditorScrollbarRadius = 4.0f;

inline ScrollOptions default_editor_scroll_options() {
    ScrollOptions options;
    options.enabled = true;
    options.axis = ScrollAxis::Both;
    options.reserve_space = false;
    options.width = kEditorScrollbarWidth;
    options.hover_width = kEditorScrollbarHoverWidth;
    options.radius = kEditorScrollbarRadius;
    return options;
}

// ── Minimap -------------------------------------------------------------------
// The editor minimap mirrors Zed's design: a narrow lane on the right built
// from compact, cached per-line color segments (no text shaping or glyph
// layout), a viewport thumb painted from the Theme minimap tokens, and
// click/drag/wheel navigation. The lane uses the same proportions as Zed:
// 15% of the editor width, capped at 80 minimap columns, hidden below 20.
inline constexpr float kEditorMinimapWidthFraction = 0.15f;
inline constexpr float kEditorMinimapMinWidthColumns = 20.0f;
inline constexpr float kEditorMinimapMaxWidthColumns = 80.0f;
inline constexpr float kEditorMinimapColumnWidth = 1.2f;
// Zed renders its linked minimap editor at a 2 px font with ~1.3 line height;
// 2.5 logical px per source line is the compact block equivalent.
inline constexpr float kEditorMinimapLineHeight = 2.5f;
inline constexpr float kEditorMinimapLineFill = 0.58f;
inline constexpr float kEditorMinimapMinSegmentWidth = 1.0f;
inline constexpr float kEditorMinimapMinLineThickness = 1.0f;
inline constexpr int kEditorMinimapMaxSegmentsPerLine = 64;
inline constexpr int kEditorMinimapTabColumns = 4;
// Compact block LOD: same-color runs separated by at most this many spaces
// merge into one rectangle (0 preserves every single-character gap). At
// 1.2px/column a one-space gap is ~1px, so merging it cuts rect batches on
// plain text by several times with no visible readability loss.
inline constexpr int kEditorMinimapMergeGapColumns = 1;
// Zed pads the minimap element by 4 px inside the hit area (drop shadow
// room); the same inset keeps text away from the lane edges.
inline constexpr float kEditorMinimapPadding = 4.0f;
inline constexpr float kEditorMinimapViewportMinHeight = 12.0f;
inline constexpr float kEditorMinimapViewportBorderWidth = 1.0f;
inline constexpr float kEditorMinimapWheelLines = 3.0f;
inline constexpr float kEditorMinimapOpacity = 1.0f;

// All appearance and behavior of the minimap lives here. Transparent color
// fields mean "derive from Theme" (minimap tokens with fallbacks), so theme
// switching recolors the minimap without any extra configuration.
struct MinimapOptions {
    bool enabled = true;
    // When false the lane only paints; clicks/drags/wheel over it are ignored.
    bool interactive = true;
    // Zed hides the viewport thumb when the whole document fits in the editor.
    bool show_viewport = true;

    // Geometry. `width == 0` uses the Zed-style automatic width:
    // min(editor_width * width_fraction, max_width_columns * column_width)
    // plus horizontal padding; the minimap is hidden when the content part is
    // narrower than min_width_columns * column_width. An explicit positive
    // width overrides the automatic width (padding included).
    float width = 0.0f;
    float width_fraction = kEditorMinimapWidthFraction;
    float min_width_columns = kEditorMinimapMinWidthColumns;
    float max_width_columns = kEditorMinimapMaxWidthColumns;
    float column_width = kEditorMinimapColumnWidth;
    float line_height = kEditorMinimapLineHeight;
    // Fraction of line_height painted by a segment; the rest is the row gap.
    float line_fill = kEditorMinimapLineFill;
    float min_segment_width = kEditorMinimapMinSegmentWidth;
    float min_line_thickness = kEditorMinimapMinLineThickness;
    int max_segments_per_line = kEditorMinimapMaxSegmentsPerLine;
    int tab_columns = kEditorMinimapTabColumns;
    int merge_gap_columns = kEditorMinimapMergeGapColumns;
    float padding = kEditorMinimapPadding;
    float opacity = kEditorMinimapOpacity;

    // Viewport thumb + wheel behavior.
    float viewport_min_height = kEditorMinimapViewportMinHeight;
    float viewport_border_width = kEditorMinimapViewportBorderWidth;
    float wheel_lines = kEditorMinimapWheelLines;

    // Color overrides. Transparent = Theme token / syntax role color.
    Color background = colors::transparent;
    Color viewport_fill = colors::transparent;
    Color viewport_hover_fill = colors::transparent;
    Color viewport_active_fill = colors::transparent;
    Color viewport_border = colors::transparent;
    Color text_color = colors::transparent;
    Color keyword_color = colors::transparent;
    Color string_color = colors::transparent;
    Color comment_color = colors::transparent;
    Color number_color = colors::transparent;
    Color type_color = colors::transparent;
    Color punctuation_color = colors::transparent;
};

inline MinimapOptions default_editor_minimap_options() {
    return MinimapOptions{};
}

// ── Diff review types ---------------------------------------------------------
// Data-only description of a change set. Hosts build documents from two texts
// with diff_file_from_texts() or from a unified patch with parse_diff_patch();
// diff state, expansion and the viewer are owned by the code_editor component.

enum class DiffViewMode : uint8_t { Unified, Split };

enum class DiffLineKind : uint8_t { Context, Added, Removed };

enum class DiffFileStatus : uint8_t { Modified, Added, Deleted, Renamed, Copied };

// One line of a hunk. Line numbers are 1-based and absent on the side where the
// line does not exist. `changes` are byte ranges inside `text` that differ from
// the paired line on the other side (intra-line change highlight).
struct CodeDiffLine {
    DiffLineKind kind = DiffLineKind::Context;
    std::optional<uint32_t> old_line;
    std::optional<uint32_t> new_line;
    std::string text;
    std::vector<std::pair<uint32_t, uint32_t>> changes;
    bool no_newline = false;
};

struct CodeDiffHunk {
    uint32_t old_start = 0;
    uint32_t old_count = 0;
    uint32_t new_start = 0;
    uint32_t new_count = 0;
    std::string section;
    std::vector<CodeDiffLine> lines;
};

struct CodeDiffFile {
    // Path shown in headers. For renames this is the new path and old_path
    // carries the previous one; for deleted files it is the deleted path.
    std::string path;
    std::string old_path;
    DiffFileStatus status = DiffFileStatus::Modified;
    bool binary = false;
    std::vector<CodeDiffHunk> hunks;
    // Full source texts when the document is source-backed. Present for
    // diff_file_from_texts(); lets untouched ranges expand in place.
    std::string old_text;
    std::string new_text;
    uint32_t additions = 0;
    uint32_t deletions = 0;
    // Optional language override for syntax highlighting. Empty uses the
    // editor's configured syntax id.
    std::string syntax;
};

struct CodeDiff {
    std::vector<CodeDiffFile> files;
};

// Totals computed from a diff document (or from a code_editor instance in
// diff mode), so any component can render its own diff summary.
struct DiffSummary {
    uint32_t files = 0;
    uint32_t additions = 0;
    uint32_t deletions = 0;
};

struct DiffFileSummary {
    std::string path;
    std::string old_path;
    DiffFileStatus status = DiffFileStatus::Modified;
    uint32_t additions = 0;
    uint32_t deletions = 0;
};

struct CodeEditorProps {
    std::string name;
    std::string value;
    float size = 14.0f;
    // Language id for syntax ("none" = plain text). Consumed by the syntax
    // provider bridge; with no provider attached the editor stays plain.
    std::string syntax = "none";
    bool read_only = false;
    // Font family for the code area. Default "monospace" = the engine's
    // embedded mono chain (Obel Mono first, Lilex fallback). Empty also
    // means the engine mono default. Any other value is an explicit family
    // (must be registered via txt::api load_*). Override engine-wide with
    // code_editor::set_default_editor_font_family().
    std::string font_family = "monospace";
    // Host-owned syntax provider (grammar + .scm queries + config). Null
    // (or an unknown language) keeps the editor plain.
    const SyntaxProvider* syntax_provider = nullptr;
    // Called with the full buffer text after every edit (host persists/marks).
    std::function<void(const std::string&)> on_change;
    // Pointer moved over the text (window-space position is Ui::pointer_position()).
    // The host owns the dwell timer and asks the LSP server.
    std::function<void(const EditorHoverEvent&)> on_hover_move;
    // Pointer left the editor surface (host hides its hover/completion).
    std::function<void()> on_hover_leave;
    // Primary button pressed inside the text (host closes completion popups).
    std::function<void()> on_pointer_down;
    // Right click inside the editor. When set, the editor places the caret at
    // the click, focuses itself and calls this with the window-space position
    // instead of leaving the event to an ancestor/global menu. Hosts build
    // their own menu (undo/redo, cut/copy/paste, select all...).
    std::function<void(Ui&, const EditorContextMenuRequest&)> on_context_menu;
    // Auto-pairing on typed characters (openers insert their closer,
    // closers skip over an existing one, Backspace between a pair removes
    // both, Enter between a pair expands). Hosts customize the rule table
    // per editor via set/add_editor_autopair*; this only toggles it.
    bool auto_pair = true;
    // When false the host IME service ignores composition/commit for this
    // editor surface; normal keyboard input is unchanged either way.
    bool ime_enabled = true;
    // Legacy flags kept for source compatibility with the previous editor;
    // the editor's own selection model supersedes them.
    bool selectable = true;
    bool selection_bezier = true;
    // Corner radius of the whole editor surface and its scroll viewport.
    // -1 = Theme::radius_input, 0 = square; pass the containing panel's radius
    // to make the editor sit flush inside it. The per-corner fields override
    // the general radius; -1 keeps the general one, 0 makes that corner square.
    float radius = -1.0f;
    float radius_tl = -1.0f;
    float radius_tr = -1.0f;
    float radius_br = -1.0f;
    float radius_bl = -1.0f;
    // Custom scroll options. Nullopt = the editor's own default scrollbar
    // (default_editor_scroll_options(): wider bar, rounded corners). Assign
    // any BambooUI ScrollOptions to remove that default and customize width,
    // radius, opacity, color, gradients, liquid glass, hover states, etc.
    // The editor keeps scrolling enabled on both axes with overlay bars.
    std::optional<ScrollOptions> scroll;
    // Minimap options (default: enabled, Theme-sized lane on the right).
    // Nullopt uses default_editor_minimap_options(). Also switchable/customizable
    // per editor with set_editor_minimap_enabled()/set_editor_minimap_options().
    // Disabling removes the lane entirely and gives the width back to the editor.
    std::optional<MinimapOptions> minimap;
    // Spaces/tabs marker mode. Also switchable at runtime per editor with
    // set_editor_whitespace()/editor_whitespace().
    WhitespaceMode whitespace = WhitespaceMode::Selection;
    // Caret motion between columns. Off keeps it instant; Slide eases it with
    // the clip the component manifest binds to role "caret". Also switchable
    // per editor with set_editor_caret_animation().
    CaretAnimation caret_animation = CaretAnimation::Off;
    // Caret motion between lines. Off snaps to the new row; Slide eases it
    // with the clip bound to role "caret_line". Independent from the column
    // animation, so a host can enable one, both or neither.
    CaretLineAnimation caret_line_animation = CaretLineAnimation::Off;
};

// One auto-pairing rule for the public API (see logic/autopairing). Strings
// so multi-char pairs ("/*" -> "*/") work the same as single characters.
struct EditorAutopair {
    std::string open;
    std::string close;
};

// --- Registrable shortcuts ---------------------------------------------------
// Key codes are GLFW key codes. Modifier bits mirror GLFW_MOD_* values, so
// combos can be written without including GLFW. A combo matches an event
// when the key matches and every required modifier bit is present.
inline constexpr int kShortcutModShift = 0x1;
inline constexpr int kShortcutModControl = 0x2;
inline constexpr int kShortcutModAlt = 0x4;
inline constexpr int kShortcutModSuper = 0x8;

enum class EditorShortcutAction { ZoomIn, ZoomOut, ZoomReset };

struct EditorShortcutCombo {
    int key = 0;  // GLFW_KEY_* code
    int mods = 0; // required kShortcutMod* bits
};

// Zoom range/step for the Zoom* shortcut actions and the zoom API.
inline constexpr float kEditorMinZoom = 0.25f;
inline constexpr float kEditorMaxZoom = 8.0f;
inline constexpr float kEditorZoomStep = 1.1f;

namespace syntax {

// Applies the code editor's text style and syntax runs to an Element.
void apply(Element& el, const CodeEditorProps& props);

} // namespace syntax
}
