#include "TextUi.hpp"

#include <bamboo/component/entry.hpp>
#include <bamboo/components/text/TextMarkdown.hpp>
#include <bamboo/components/text/TextSyntax.hpp>

#include <string_view>

namespace bamboo::txt::ui {

Element build(const TextProps& props) {
    Element el = text(props.value);
    syntax::apply(el, props);
    if (props.markdown) {
        el.text_runs(txt::markdown::parse(props.value, props.weight, props.weight_num));
    }
    return el;
}

} // namespace bamboo::txt::ui

namespace {

using namespace bamboo;

FontWeight weight_from(std::string_view name) {
    if (name == "medium") return FontWeight::Medium;
    if (name == "semibold") return FontWeight::SemiBold;
    if (name == "bold") return FontWeight::Bold;
    return FontWeight::Regular;
}

TextAlign align_from(std::string_view name) {
    if (name == "center") return TextAlign::Center;
    if (name == "end") return TextAlign::End;
    return TextAlign::Start;
}

TextWrap wrap_from(std::string_view name) {
    if (name == "nowrap" || name == "none") return TextWrap::NoWrap;
    if (name == "ellipsis") return TextWrap::Ellipsis;
    return TextWrap::Wrap;
}

// The component owns its data mapping: the core only hands it the Props bag.
txt::TextProps to_text_props(const Props& props) {
    txt::TextProps out;
    out.value = props.string("value", out.value);
    out.size = static_cast<float>(props.number("size", out.size));
    out.weight = weight_from(props.string("weight", "regular"));
    out.line_height = static_cast<float>(props.number("line_height", out.line_height));
    out.letter_spacing = static_cast<float>(props.number("letter_spacing", out.letter_spacing));
    out.align = align_from(props.string("align", "start"));
    out.wrap = wrap_from(props.string("wrap", "wrap"));
    out.line_clamp = static_cast<int>(props.number("line_clamp", 0.0));
    out.markdown = props.boolean("markdown", true);
    out.selectable = props.boolean("selectable", true);
    return out;
}

Element build_text(Ui&, const Props& props) { return txt::ui::build(to_text_props(props)); }

} // namespace

BAMBOO_COMPONENT_ENTRY(text, build_text)
