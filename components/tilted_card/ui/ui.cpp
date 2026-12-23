#include <bamboo/component/entry.hpp>
#include <bamboo/components/tilted_card/TiltedCardApi.hpp>
namespace {
using namespace bamboo;
Element build_tilted_card(Ui&, const Props& p) {
    tiltedcard::TiltedCardProps props;
    props.width = float(p.number("width", props.width));
    props.height = float(p.number("height", props.height));
    props.radius = float(p.number("radius", props.radius));
    props.padding = float(p.number("padding", props.padding));
    props.max_tilt = float(p.number("max_tilt", props.max_tilt));
    props.perspective = float(p.number("perspective", props.perspective));
    props.scale_hover = float(p.number("scale_hover", props.scale_hover));
    props.glare = float(p.number("glare", props.glare));
    props.title = p.string("title", props.title);
    props.subtitle = p.string("subtitle", props.subtitle);
    props.surface = p.string("surface", props.surface);
    props.title_color = p.string("title_color", props.title_color);
    props.subtitle_color = p.string("subtitle_color", props.subtitle_color);
    props.border_color = p.string("border_color", props.border_color);
    props.glare_color = p.string("glare_color", props.glare_color);
    props.title_size = float(p.number("title_size", props.title_size));
    props.subtitle_size = float(p.number("subtitle_size", props.subtitle_size));
    return tiltedcard::build(props);
}
}
BAMBOO_COMPONENT_ENTRY(tilted_card, build_tilted_card)
