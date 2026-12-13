#pragma once

#include <bamboo/components/code_editor/CodeEditorTypes.hpp>
#include <bamboo/ui/element.hpp>

namespace bamboo { class Ui; }

namespace bamboo::code_editor::logic { struct EditorState; }

namespace bamboo::code_editor::ui::input {

// Keyboard/char handlers for a focused editor surface. Returning true
// consumes the event before the host's text-edit handling.
bool handle_key(logic::EditorState& state, Ui& ui, const CodeEditorProps& props,
                int key, int action, int mods);
bool handle_char(logic::EditorState& state, Ui& ui, const CodeEditorProps& props,
                 unsigned int codepoint);

// Keeps the caret line inside the editor's scroll viewport. Call after a key
// or char changed the selection: the scroll metrics come from the last laid
// out frame, so it works from callbacks without waiting for another build.
void reveal_caret(Ui& ui, const CodeEditorProps& props, logic::EditorState& state);

// Pointer down/move/up on the editor root (local px), with capture handled
// by the host's surface plumbing.
void attach_pointer(Element& root, logic::EditorState& state, Ui& ui,
                    const CodeEditorProps& props);

// Marks the editor dirty in Ui state (forces the next rebuild) and, for
// edits, notifies the host with the new buffer text.
void touch(Ui& ui, const CodeEditorProps& props, logic::EditorState& state, bool edited);

} // namespace bamboo::code_editor::ui::input
