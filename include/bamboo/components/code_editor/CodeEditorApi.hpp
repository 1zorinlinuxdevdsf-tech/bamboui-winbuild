#pragma once
#include <bamboo/components/code_editor/CodeEditorTypes.hpp>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace bamboo { class Ui; }

namespace bamboo::code_editor {

// Builds a full editor surface (buffer, selection, gutter, scrolling,
// keyboard/pointer input) as one focusable component. State survives
// rebuilds under props.name; distinct names are distinct documents.
Element build(Ui& ui, const CodeEditorProps& props);

// Compiles and caches the provider's tree-sitter query tables for one
// language, so the first editor of that language does not pay the query
// compilation on its opening frame. No Ui or editor tree is touched; calls are
// safe from a worker thread as long as the provider allows concurrent reads.
void prewarm_syntax(const SyntaxProvider& provider, std::string_view lang_id);

// Host-supplied underlines (diagnostics, search hits, …). 0-based lines and
// BYTE columns inside the line. Replaces the previous set; an empty vector
// clears. The editor paints them with the requested stroke style.
void set_editor_underlines(Ui& ui, std::string_view editor_name,
                           std::vector<EditorUnderline> underlines);
void clear_editor_underlines(Ui& ui, std::string_view editor_name);
std::vector<EditorUnderline> editor_underlines(std::string_view editor_name);

// ERROR / MISSING nodes from the last parse (0-based lines and byte columns).
// Empty when the language has no parser or the document is clean.
std::vector<SyntaxIssue> syntax_issues(std::string_view editor_name);

// Current buffer text for the named editor (empty when unknown).
std::string buffer_text(std::string_view name);

// Basic editor actions for host menus (context menu, command palette). They
// run the same operations as the keyboard shortcuts, notify on_change exactly
// once and respect the editor's read_only prop. The *_can_* getters feed the
// enabled state of menu rows.
bool editor_undo(Ui& ui, std::string_view editor_name);
bool editor_redo(Ui& ui, std::string_view editor_name);
bool editor_cut(Ui& ui, std::string_view editor_name);
bool editor_copy(Ui& ui, std::string_view editor_name);
bool editor_paste(Ui& ui, std::string_view editor_name);
bool editor_select_all(Ui& ui, std::string_view editor_name);
[[nodiscard]] bool editor_has_selection(std::string_view editor_name);
[[nodiscard]] bool editor_can_undo(std::string_view editor_name);
[[nodiscard]] bool editor_can_redo(std::string_view editor_name);
[[nodiscard]] bool editor_read_only(std::string_view editor_name);

// Drops the named editor's state (call when its tab/document closes).
void close_editor(std::string_view name);

// --- Editor font -------------------------------------------------------------
// Editors render in a monospace font by default: the engine embeds Obel Mono
// (the Innerta / scrakk-web editor mono, with Lilex as fallback chain) and
// the generic family "monospace" resolves to it. The UI/theme default font
// never reaches the editor on its own. Change the editor font with:
//   * CodeEditorProps::font_family per build (explicit family), or
//   * set_default_editor_font_family() for every default editor, or
//   * set_editor_font_family(name, ...) for one editor instance.
// An empty family resets to the embedded "monospace" default.
void set_default_editor_font_family(std::string_view family);
std::string default_editor_font_family(); // "monospace" until changed
void set_editor_font_family(std::string_view editor_name, std::string_view family);
std::string editor_font_family(std::string_view editor_name); // effective family

// --- Zoom + registrable shortcuts --------------------------------------------
// Zoom is a per-editor scale over CodeEditorProps::size (1.0 = 100%). The
// built-in ZoomIn/ZoomOut/ZoomReset shortcut actions change it (defaults:
// Ctrl+= / Ctrl+KP_Add, Ctrl+- / Ctrl+KP_Subtract, Ctrl+0 / Ctrl+KP_0), and
// these calls do the same from host code. The scroll offset rescales with
// the size so the same content stays anchored.
void set_editor_zoom(Ui& ui, std::string_view editor_name, float scale);
float editor_zoom(std::string_view editor_name);
void zoom_editor_in(Ui& ui, std::string_view editor_name);
void zoom_editor_out(Ui& ui, std::string_view editor_name);
void reset_editor_zoom(Ui& ui, std::string_view editor_name);
// Zoom applied to editor states created afterwards (existing ones keep
// theirs). 1.0 = 100%.
void set_default_editor_zoom(float scale);
float default_editor_zoom();

// Selection highlight shape: Monaco-style bezier polygon when on (the
// per-editor default comes from CodeEditorProps::selection_bezier, true),
// plain squared bands when off. The per-editor setter wins over props.
void set_editor_selection_bezier(Ui& ui, std::string_view editor_name, bool on);
bool editor_selection_bezier(std::string_view editor_name);

// Space/tab markers: None, Selection (only inside the selection, the
// default) or All. The per-editor setter wins over CodeEditorProps::whitespace.
void set_editor_whitespace(Ui& ui, std::string_view editor_name, WhitespaceMode mode);
WhitespaceMode editor_whitespace(std::string_view editor_name);

// Caret motion: Off (instant, the default) or Slide (type 1; eases between
// columns with the clip bound to the component's "caret" animation role).
// The per-editor setter wins over CodeEditorProps::caret_animation and is
// persisted in the editor state like the whitespace override.
void set_editor_caret_animation(Ui& ui, std::string_view editor_name,
                                CaretAnimation type);
CaretAnimation editor_caret_animation(std::string_view editor_name);

// Vertical caret motion: Off (instant, the default) or Slide (type 1; eases
// between rows with the clip bound to the component's "caret_line" role).
// Independent from set_editor_caret_animation, so both can be combined.
void set_editor_caret_line_animation(Ui& ui, std::string_view editor_name,
                                     CaretLineAnimation type);
CaretLineAnimation editor_caret_line_animation(std::string_view editor_name);

// Auto-pairing rule table for one editor (defaults cover the usual code
// characters; see default rules in logic/autopairing). set replaces the
// table, add appends/replaces by opener, clear empties it (pairing off
// rule-wise), and the enabled flag is the master switch on top of rules.
void set_editor_autopairs(std::string_view editor_name, std::vector<EditorAutopair> pairs);
void add_editor_autopair(std::string_view editor_name, std::string open, std::string close);
void clear_editor_autopairs(std::string_view editor_name);
std::vector<EditorAutopair> editor_autopairs(std::string_view editor_name);
void set_editor_autopair_enabled(std::string_view editor_name, bool on);
bool editor_autopair_enabled(std::string_view editor_name);

// Rebind the shortcuts of an action (engine-wide, every editor instance).
// set replaces the combo list, add appends one combo, clear unbinds the
// action. A combo matches on GLFW key code + required modifier bits
// (kShortcutMod*); combos should carry modifiers so they do not shadow
// typing. Hosts use this to move zoom (or future actions) to their own keys.
void set_editor_shortcuts(EditorShortcutAction action,
                          const std::vector<EditorShortcutCombo>& combos);
void add_editor_shortcut(EditorShortcutAction action, EditorShortcutCombo combo);
void clear_editor_shortcuts(EditorShortcutAction action);
std::vector<EditorShortcutCombo> editor_shortcuts(EditorShortcutAction action);

// Flat document symbols (tags.scm definitions, else generic name-field
// declarations), in document order. Lines are 0-based, end_line inclusive.
struct DocumentSymbol {
    std::string kind; // "class", "function", "method", ...
    std::string name;
    uint32_t start_offset = 0;
    uint32_t end_offset = 0;
    uint32_t line = 0;
    uint32_t end_line = 0;
};
std::vector<DocumentSymbol> document_symbols(std::string_view editor_name);

// Ancestor chain at the caret, outermost first (breadcrumb trail).
struct BreadcrumbItem {
    std::string kind;
    std::string name;
    uint32_t offset = 0;
};
std::vector<BreadcrumbItem> breadcrumb_trail(std::string_view editor_name);

uint32_t caret_offset(std::string_view editor_name);
uint32_t caret_line(std::string_view editor_name);

// Places the caret at `offset`, focuses the editor and scrolls it into view.
bool reveal_offset(Ui& ui, std::string_view editor_name, uint32_t offset);

} // namespace bamboo::code_editor
