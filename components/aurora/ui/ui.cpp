#include <bamboo/component/entry.hpp>
#include <bamboo/components/aurora/AuroraApi.hpp>
namespace {
using namespace bamboo;
using namespace bamboo::aurora::contract;
aurora::AuroraProps to_props(const Props& p) {
    aurora::AuroraProps out;
    out.width = float(p.number(kWidth, out.width));
    out.height = float(p.number(kHeight, out.height));
    out.radius = float(p.number(kRadius, out.radius));
    out.opacity = float(p.number(kOpacity, out.opacity));
    out.color_a = p.string(kColorA, out.color_a);
    out.color_b = p.string(kColorB, out.color_b);
    out.color_c = p.string(kColorC, out.color_c);
    out.background = p.string(kBackground, out.background);
    out.speed = float(p.number(kSpeed, out.speed));
    out.amplitude = float(p.number(kAmplitude, out.amplitude));
    out.density = float(p.number(kDensity, out.density));
    out.intensity = float(p.number(kIntensity, out.intensity));
    out.paint_hz = float(p.number(kPaintHz, out.paint_hz));
    out.paused = p.boolean(kPaused, out.paused);
    out.pointer_follow = p.boolean(kPointerFollow, out.pointer_follow);
    return out;
}
Element build_aurora(Ui&, const Props& p) { return aurora::build(to_props(p)); }
}
BAMBOO_COMPONENT_ENTRY(aurora, build_aurora)
