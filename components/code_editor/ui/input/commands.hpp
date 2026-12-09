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

// Pointer down/move/up on the editor root (local px), with capture handled
// by the host's surface plumbing.
void attach_pointer(Element& root, logic::EditorState& state, Ui& ui,
                    const CodeEditorProps& props);

// Marks the editor dirty in Ui state (forces the next rebuild) and, for
// edits, notifies the host with the new buffer text.
void touch(Ui& ui, const CodeEditorProps& props, logic::EditorState& state, bool edited);

} // namespace bamboo::code_editor::ui::input
