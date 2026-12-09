#pragma once
namespace bamboo { class Ui; }
#include <bamboo/components/code_editor/CodeEditorTypes.hpp>
#include <bamboo/ui/element.hpp>

namespace bamboo::code_editor::ui {

Element build(Ui& ui, const CodeEditorProps& props);

} // namespace bamboo::code_editor::ui
