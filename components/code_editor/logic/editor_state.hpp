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

#include <bamboo/components/code_editor/CodeEditorTypes.hpp>
#include <bamboo/ui/signal.hpp>

#include "autopairing/autopairing.hpp"
#include "buffer/buffer.hpp"
#include "decorations/decoration.hpp"
#include "diff/diff_state.hpp"
#include "history/undo_stack.hpp"
#include "minimap/minimap_cache.hpp"
#include "movement/motions.hpp"
#include "selection/selection.hpp"
#include "syntax_client/syntax_engine.hpp"

#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace bamboo::code_editor::logic {

// One painted minimap segment, kept so smooth-scroll updates can move the
// existing nodes in place instead of rebuilding the frame every glide step.
struct MinimapRenderedSegment {
    NodeId node = kInvalidNode;
    uint32_t line = 0;
    float y_in_row = 0.0f;
};

// Everything one editor instance owns across rebuilds: document, selection,
// history. Keyed by component name in a process-wide registry (components are
// stateless build functions; the state is not).
struct EditorState {
    EditorBuffer buffer;
    Selection selection;
    MotionState motion;
    UndoStack undo;
    // Last value accepted from the host props. While the buffer diverges from
    // it, the editor owns the text and stale prop values are ignored.
    std::string synced_value;
    bool has_synced = false;
    bool pointer_dragging = false;
    SyntaxEngine syntax;
    std::vector<std::unique_ptr<Decoration>> decorations;
    const SyntaxProvider* provider_seen = nullptr;
    std::string lang_seen;
    uint32_t syntax_seen_revision = UINT32_MAX;
    float last_font_size = 14.0f;
    // Final layout box of this editor (window-space), recorded by on_layout.
    float editor_x = 0.0f;
    float editor_y = 0.0f;
    float editor_w = 0.0f;
    float editor_h = 0.0f;
    bool editor_rect_valid = false;
    // Gutter/padding from the last viewport geometry (caret rect math).
    float gutter_width = 0.0f;
    float pad_x = 8.0f;
    // Per-editor font override (public set_editor_font_family). Empty = none.
    std::string font_family_override;
    // Family the last build actually resolved to (for the public getter).
    std::string effective_font_family;
    // Zoom scale over props.size (1.0 = 100%). Applied on every build;
    // changed by the Zoom* shortcuts or the public zoom API.
    float zoom = 1.0f;
    // Auto-pairing engine (logic/autopairing): rules + enabled flag for
    // this editor. Seeded from props.auto_pair on the first build unless
    // the host already configured it through the public API.
    AutopairEngine autopair;
    // Latest host callback/flag from the build, so public menu actions
    // (undo/redo/cut/paste) notify the host exactly like keyboard edits.
    std::function<void(const std::string&)> on_change;
    bool read_only = false;
    bool props_read_only = false;
    std::optional<bool> read_only_override;
    // Non-null while the instance is presenting a diff instead of the buffer.
    std::unique_ptr<DiffState> diff;
    // Selection highlight shape override (public set_editor_selection_bezier).
    // Nullopt = follow CodeEditorProps::selection_bezier (default true =
    // Monaco-style bezier polygon; false = plain squared bands).
    std::optional<bool> selection_bezier_override;
    bool effective_selection_bezier = true;
    std::optional<WhitespaceMode> whitespace_override;
    WhitespaceMode effective_whitespace = WhitespaceMode::Selection;
    // Host-supplied diagnostic underlines (diagnostics store -> API). The
    // underline decoration keeps a reference to this vector, so replacing its
    // contents updates the paint without rebuilding the decoration stack.
    std::vector<EditorUnderline> underlines;
    // Caret motion override (public set_editor_caret_animation). Nullopt =
    // follow CodeEditorProps::caret_animation (default Off).
    std::optional<CaretAnimation> caret_animation_override;
    CaretAnimation effective_caret_animation = CaretAnimation::Off;
    std::optional<CaretLineAnimation> caret_line_animation_override;
    CaretLineAnimation effective_caret_line_animation = CaretLineAnimation::Off;
    // Scrollbar override (public set_editor_scroll_options). Nullopt = follow
    // CodeEditorProps::scroll, or the editor's own default scrollbar when the
    // props don't provide one either.
    std::optional<ScrollOptions> scroll_override;
    ScrollOptions effective_scroll_options = default_editor_scroll_options();
    bool using_default_scrollbar = true;
    // Minimap configuration. props_minimap_options is the latest base from
    // CodeEditorProps::minimap (or defaults); minimap_override replaces it,
    // minimap_enabled_override is the runtime master switch on top. The
    // resolved values are kept in effective_minimap_options so the getters
    // and pointer handlers see changes before the next build.
    MinimapOptions props_minimap_options = default_editor_minimap_options();
    std::optional<MinimapOptions> minimap_override;
    std::optional<bool> minimap_enabled_override;
    MinimapOptions effective_minimap_options = default_editor_minimap_options();
    bool minimap_active = false;
    Rect minimap_rect{};
    bool minimap_rect_valid = false;
    bool minimap_dragging = false;
    float minimap_drag_last_y = 0.0f;
    float minimap_drag_progress = 0.0f;
    bool minimap_hovering_thumb = false;
    minimap::MinimapCache minimap_cache;
    // Nodes of the last built minimap frame, used by on_viewport_scroll to
    // shift the visible window and thumb in place during smooth scrolling.
    NodeId minimap_lane_node = kInvalidNode;
    NodeId minimap_batch_node = kInvalidNode;
    NodeId minimap_thumb_node = kInvalidNode;
    float minimap_lane_width = 0.0f;
    float minimap_line_height = 0.0f;
    float minimap_content_width = 0.0f;
    float minimap_segment_height = 0.0f;
    Theme minimap_theme{};
    bool minimap_theme_valid = false;
    uint32_t minimap_built_first = 0;
    uint32_t minimap_built_last = 0;
    size_t minimap_pool_used = 0;
    std::vector<MinimapRenderedSegment> minimap_rendered_segments;
    // Last line where the caret players were sampled. A line change snaps the
    // column player unless the vertical player is also animating; the vertical
    // player itself retargets from the previous row. Valid=false (first draw,
    // document reload, animation toggled on) snaps both players.
    uint32_t caret_anim_line = UINT32_MAX;
    bool caret_anim_valid = false;
    // Last line seen by reveal_caret. A vertical jump (line change) lets the
    // horizontal reveal return to the left margin instead of keeping the old
    // line's pan offset when the new caret happens to be inside the viewport.
    uint32_t reveal_line = UINT32_MAX;
    bool reveal_line_valid = false;
    // Single-entry cache for pointer hit-testing: char stops + prefix widths
    // of one line (the line under the pointer during a drag). Keyed by
    // buffer revision + line + size + family; avoids re-measuring the line
    // on every mouse-move event.
    uint32_t measure_rev = UINT32_MAX;
    uint32_t measure_line = 0;
    float measure_size = 0.0f;
    std::string measure_family;
    std::vector<uint32_t> measure_stops;
    std::vector<float> measure_widths;
    // Full-document horizontal extent, cached per buffer revision + font.
    // The viewport children are virtualized to the visible window; without
    // this the scrollbar thumb width would change while scrolling vertically
    // whenever a longer/shorter line enters the built window.
    uint32_t doc_width_rev = UINT32_MAX;
    float doc_width_size = -1.0f;
    std::string doc_width_family;
    float doc_max_line_width = 0.0f;
};

EditorState& editor_state_for(std::string_view name);
void erase_editor_state(std::string_view name);

// Cursor snapshot + reactive cell for host bindings (see CodeEditorApi.hpp).
EditorCursorPosition compute_cursor_position(EditorState& state);
Signal<EditorCursorPosition>& cursor_signal_for(std::string_view name);
void publish_cursor_position(std::string_view name, EditorState& state);

// Engine-wide editor font default. Empty resets to the "monospace" generic
// (embedded Obel Mono chain). Editors whose props name no explicit family
// follow this value.
void set_default_editor_font_family(std::string_view family);
std::string default_editor_font_family();

// Effective family for one build: per-editor override wins, then an explicit
// props family (anything but the "monospace" sentinel / empty), then the
// engine-wide editor default.
std::string resolve_editor_font_family(std::string_view props_family,
                                       const EditorState& state);

// Zoom: per-editor scale, engine-wide default for new states, clamped to
// [kEditorMinZoom, kEditorMaxZoom].
float clamp_editor_zoom(float scale);
void set_default_editor_zoom(float scale);
float default_editor_zoom();

// Registrable shortcuts (engine-wide). Defaults: ZoomIn = Ctrl+Equal /
// Ctrl+KP_Add, ZoomOut = Ctrl+Minus / Ctrl+KP_Subtract, ZoomReset = Ctrl+0 /
// Ctrl+KP_0. The public API forwards here.
void set_editor_shortcuts(EditorShortcutAction action,
                          const std::vector<EditorShortcutCombo>& combos);
void add_editor_shortcut(EditorShortcutAction action, EditorShortcutCombo combo);
void clear_editor_shortcuts(EditorShortcutAction action);
const std::vector<EditorShortcutCombo>& editor_shortcuts(EditorShortcutAction action);
bool shortcut_matches(const EditorShortcutCombo& combo, int key, int mods);

} // namespace bamboo::code_editor::logic
