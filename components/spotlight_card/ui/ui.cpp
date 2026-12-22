#include <bamboo/component/entry.hpp>
#include <bamboo/components/spotlight_card/SpotlightCardApi.hpp>
namespace {
using namespace bamboo;
Element build_spotlight_card(Ui&, const Props& p) {
    spotlightcard::SpotlightCardProps props;
    props.width = float(p.number("width", props.width));
    props.height = float(p.number("height", props.height));
    props.radius = float(p.number("radius", props.radius));
    props.padding = float(p.number("padding", props.padding));
    props.intensity = float(p.number("intensity", props.intensity));
    props.spotlight_size = float(p.number("spotlight_size", props.spotlight_size));
    props.title = p.string("title", props.title);
    props.subtitle = p.string("subtitle", props.subtitle);
    props.title_color = p.string("title_color", props.title_color);
    props.subtitle_color = p.string("subtitle_color", props.subtitle_color);
    props.surface = p.string("surface", props.surface);
    props.spotlight_color = p.string("spotlight_color", props.spotlight_color);
    props.border_color = p.string("border_color", props.border_color);
    props.title_size = float(p.number("title_size", props.title_size));
    props.subtitle_size = float(p.number("subtitle_size", props.subtitle_size));
    return spotlightcard::build(props);
}
}
BAMBOO_COMPONENT_ENTRY(spotlight_card, build_spotlight_card)
