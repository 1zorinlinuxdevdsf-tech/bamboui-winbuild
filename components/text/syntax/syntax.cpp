#include <bamboo/components/text/TextSyntax.hpp>

namespace bamboo::txt::syntax {

void apply(Element& el, const TextProps& props) {
    el.text_size(props.size)
        .font_weight(props.weight)
        .leading(props.line_height)
        .letter_spacing(props.letter_spacing)
        .text_align(props.align)
        .text_wrap(props.wrap)
        .line_clamp(props.line_clamp)
        .text_selectable(props.selectable);
    if (props.weight_num > 0.0f) el.font_weight_num(props.weight_num);
}

} // namespace bamboo::txt::syntax
