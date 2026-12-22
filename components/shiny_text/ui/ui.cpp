#include <bamboo/component/entry.hpp>
#include <bamboo/components/shiny_text/ShinyTextApi.hpp>
namespace bamboo::shinytext {
Gradient initial_gradient(const ShinyTextProps& props);
Element make(const ShinyTextProps& props, Ui* ui);
}
namespace {
using namespace bamboo;
Element build_shiny_text(Ui& ui, const Props& p) {
    shinytext::ShinyTextProps props;
    props.text = p.string("text", props.text);
    props.color = p.string("color", props.color);
    props.shine_color = p.string("shine_color", props.shine_color);
    props.size = float(p.number("size", props.size));
    props.angle = float(p.number("angle", props.angle));
    props.bold = p.boolean("bold", props.bold);
    props.animated = false; // registry wiring attaches the manifest loop below
    Element el = shinytext::build(props);
    el.text_gradient(shinytext::initial_gradient(props));
    el.text_color(colors::transparent);
    return el;
}
}
BAMBOO_COMPONENT_ENTRY(shiny_text, build_shiny_text)
