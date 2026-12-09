#include <bamboo/components/code_editor/CodeEditorTypes.hpp>

namespace bamboo::code_editor::syntax {

void apply(Element& el, const CodeEditorProps& props) {
    el.text_size(props.size)
        .leading(1.35f)
        .text_wrap(TextWrap::NoWrap)
        .text_selectable(props.selectable);
    if (props.syntax != "none") {
        el.text_runs(bamboo::code_editor::syntax_runs(props.value, props.syntax));
    }
}

} // namespace bamboo::code_editor::syntax
