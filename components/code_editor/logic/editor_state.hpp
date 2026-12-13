#pragma once

#include <bamboo/components/code_editor/CodeEditorTypes.hpp>

#include "autopairing/autopairing.hpp"
#include "buffer/buffer.hpp"
#include "decorations/decoration.hpp"
#include "history/undo_stack.hpp"
#include "movement/motions.hpp"
#include "selection/selection.hpp"
#include "syntax_client/syntax_engine.hpp"

#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace bamboo::code_editor::logic {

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
    // Last line where the caret players were sampled. A line change snaps the
    // column player unless the vertical player is also animating; the vertical
    // player itself retargets from the previous row. Valid=false (first draw,
    // document reload, animation toggled on) snaps both players.
    uint32_t caret_anim_line = UINT32_MAX;
    bool caret_anim_valid = false;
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
};

EditorState& editor_state_for(std::string_view name);
void erase_editor_state(std::string_view name);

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
