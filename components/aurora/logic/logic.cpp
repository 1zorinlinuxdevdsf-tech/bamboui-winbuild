#include <bamboo/components/aurora/AuroraLogic.hpp>
#include <algorithm>
namespace bamboo::aurora::logic {
shadersurface::ShaderSurfaceProps to_surface_props(const AuroraProps& props) {
    shadersurface::ShaderSurfaceProps out;
    out.preset = "aurora";
    out.width = std::max(0.0f, props.width);
    out.height = std::max(0.0f, props.height);
    out.radius = std::max(0.0f, props.radius);
    out.opacity = std::clamp(props.opacity, 0.0f, 1.0f);
    out.paint_hz = props.paint_hz;
    out.paused = props.paused;
    out.pointer_follow = props.pointer_follow;
    out.numbers["speed"] = double(std::max(0.0f, props.speed));
    out.numbers["amplitude"] = double(std::clamp(props.amplitude, 0.0f, 1.0f));
    out.numbers["density"] = double(std::clamp(props.density, 0.2f, 8.0f));
    out.numbers["intensity"] = double(std::clamp(props.intensity, 0.0f, 2.0f));
    out.colors["color_a"] = props.color_a.empty() ? "#7c5cff" : props.color_a;
    out.colors["color_b"] = props.color_b.empty() ? "#2ee6d6" : props.color_b;
    out.colors["color_c"] = props.color_c.empty() ? "#ff5fa2" : props.color_c;
    out.colors["background"] = props.background.empty() ? "#06070d" : props.background;
    return out;
}
}
