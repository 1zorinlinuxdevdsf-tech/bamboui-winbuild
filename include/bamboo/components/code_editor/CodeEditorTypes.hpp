#pragma once
#include <bamboo/ui/element.hpp>
#include <bamboo/ui/text_run.hpp>
#include <bamboo/components/code_editor/CodeSyntax.hpp>
#include <bamboo/components/code_editor/SyntaxProvider.hpp>
#include <functional>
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
