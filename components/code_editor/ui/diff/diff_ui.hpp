#pragma once

#include <bamboo/components/code_editor/CodeEditorTypes.hpp>
#include <bamboo/ui/element.hpp>

namespace bamboo { class Ui; }

namespace bamboo::code_editor::logic { struct EditorState; }

namespace bamboo::code_editor::ui::diff {

Element build(Ui& ui, const CodeEditorProps& props, logic::EditorState& state);

} // namespace bamboo::code_editor::ui::diff
