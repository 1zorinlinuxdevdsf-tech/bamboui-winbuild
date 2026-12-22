#include "CanvasUi.hpp"

#include <bamboo/component/entry.hpp>
#include <bamboo/components/canvas/CanvasApi.hpp>

namespace bamboo::canvas::ui {
Element build(const CanvasProps& props) { return ::bamboo::canvas::build(props); }
}

namespace {
using namespace bamboo;

canvas::CanvasProps to_props(const Props& props) {
    canvas::CanvasProps out;
    out.preset = props.string("preset", out.preset);
    out.width = float(props.number("width", out.width));
    out.height = float(props.number("height", out.height));
    out.radius = float(props.number("radius", out.radius));
    out.opacity = float(props.number("opacity", out.opacity));
    out.paint_hz = float(props.number("paint_hz", out.paint_hz));
    out.paused = props.boolean("paused", out.paused);
    return out;
}

Element build_canvas(Ui&, const Props& props) {
    return canvas::ui::build(to_props(props));
}
} // namespace

BAMBOO_COMPONENT_ENTRY(canvas, build_canvas)
