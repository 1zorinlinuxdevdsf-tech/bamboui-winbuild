#pragma once
#include <bamboo/ui/element.hpp>
#include <bamboo/ui/text_run.hpp>
#include <bamboo/components/code_editor/CodeSyntax.hpp>
#include <bamboo/components/code_editor/SyntaxProvider.hpp>
#include <functional>
#include <string>

namespace bamboo::code_editor {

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
    // Auto-pairing on typed characters (openers insert their closer,
    // closers skip over an existing one, Backspace between a pair removes
    // both, Enter between a pair expands). Hosts customize the rule table
    // per editor via set/add_editor_autopair*; this only toggles it.
    bool auto_pair = true;
    // Legacy flags kept for source compatibility with the previous editor;
    // the editor's own selection model supersedes them.
    bool selectable = true;
    bool selection_bezier = true;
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
