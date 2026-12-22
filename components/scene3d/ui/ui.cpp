#include "Scene3DUi.hpp"

#include <bamboo/component/entry.hpp>
#include <bamboo/components/scene3d/Scene3DApi.hpp>

namespace bamboo::scene3d::ui {
Element build(const Scene3DProps& props) { return ::bamboo::scene3d::build(props); }
}

namespace {
using namespace bamboo;

scene3d::Scene3DProps to_props(const Props& props) {
    scene3d::Scene3DProps out;
    out.preset = props.string("preset", out.preset);
    out.width = float(props.number("width", out.width));
    out.height = float(props.number("height", out.height));
    out.radius = float(props.number("radius", out.radius));
    out.opacity = float(props.number("opacity", out.opacity));
    out.resolution_scale = float(props.number("resolution_scale", out.resolution_scale));
    out.paint_hz = float(props.number("paint_hz", out.paint_hz));
    out.paused = props.boolean("paused", out.paused);
    out.time_offset = float(props.number("time_offset", out.time_offset));
    return out;
}

Element build_scene3d(Ui&, const Props& props) {
    return scene3d::ui::build(to_props(props));
}
} // namespace

BAMBOO_COMPONENT_ENTRY(scene3d, build_scene3d)
