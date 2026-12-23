#include "ShaderSurfaceUi.hpp"

#include <bamboo/component/entry.hpp>
#include <bamboo/components/shader_surface/ShaderSurfaceApi.hpp>
#include <bamboo/core/log.hpp>

namespace bamboo::shadersurface::ui {

Element build(const ShaderSurfaceProps& props) { return ::bamboo::shadersurface::build(props); }

} // namespace bamboo::shadersurface::ui

namespace {

using namespace bamboo;

shadersurface::ShaderSurfaceProps to_props(const Props& props) {
    shadersurface::ShaderSurfaceProps out;
    out.preset = props.string("preset", out.preset);
    out.texture = props.string("texture", out.texture);
    out.width = float(props.number("width", out.width));
    out.height = float(props.number("height", out.height));
    out.radius = float(props.number("radius", out.radius));
    out.opacity = float(props.number("opacity", out.opacity));
    out.resolution_scale = float(props.number("resolution_scale", out.resolution_scale));
    out.paint_hz = float(props.number("paint_hz", out.paint_hz));
    out.paused = props.boolean("paused", out.paused);
    out.pointer_follow = props.boolean("pointer_follow", out.pointer_follow);
    out.time_override = props.number("time_override", out.time_override);
    out.time_offset = props.number("time_offset", out.time_offset);
    out.time_speed = float(props.number("time_speed", double(out.time_speed)));
    const std::string params = props.string("params", "");
    if (!params.empty()) {
        std::string error;
        if (!shadersurface::parse_params_json(params, out, &error)) {
            BAMBOO_ERROR("%s", error.c_str());
        }
    }
    return out;
}

Element build_shader_surface(Ui&, const Props& props) {
    return shadersurface::ui::build(to_props(props));
}

} // namespace

BAMBOO_COMPONENT_ENTRY(shader_surface, build_shader_surface)
