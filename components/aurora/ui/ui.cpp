#include <bamboo/component/entry.hpp>
#include <bamboo/components/aurora/AuroraApi.hpp>
namespace {
using namespace bamboo;
aurora::AuroraProps to_props(const Props& p) {
    aurora::AuroraProps out;
    out.width = float(p.number("width", out.width));
    out.height = float(p.number("height", out.height));
    out.radius = float(p.number("radius", out.radius));
    out.opacity = float(p.number("opacity", out.opacity));
    out.color_a = p.string("color_a", out.color_a);
    out.color_b = p.string("color_b", out.color_b);
    out.color_c = p.string("color_c", out.color_c);
    out.background = p.string("background", out.background);
    out.speed = float(p.number("speed", out.speed));
    out.amplitude = float(p.number("amplitude", out.amplitude));
    out.density = float(p.number("density", out.density));
    out.intensity = float(p.number("intensity", out.intensity));
    out.paint_hz = float(p.number("paint_hz", out.paint_hz));
    out.paused = p.boolean("paused", out.paused);
    out.pointer_follow = p.boolean("pointer_follow", out.pointer_follow);
    return out;
}
Element build_aurora(Ui&, const Props& p) { return aurora::build(to_props(p)); }
}
BAMBOO_COMPONENT_ENTRY(aurora, build_aurora)
