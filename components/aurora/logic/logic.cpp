#include <bamboo/components/aurora/AuroraLogic.hpp>
#include <algorithm>
#include <string>
namespace bamboo::aurora::logic {
using namespace bamboo::aurora::contract;

shadersurface::ShaderSurfaceProps to_surface_props(const AuroraProps& props) {
    shadersurface::ShaderSurfaceProps out;
    out.preset = std::string(kSurfacePreset);
    out.width = std::max(0.0f, props.width);
    out.height = std::max(0.0f, props.height);
    out.radius = std::max(0.0f, props.radius);
    out.opacity = std::clamp(props.opacity, 0.0f, 1.0f);
    out.paint_hz = props.paint_hz;
    out.paused = props.paused;
    out.pointer_follow = props.pointer_follow;
    // Numeric ranges and defaults are owned by shaders/surfaces/aurora.json;
    // shader_surface validates/clamps the overrides against that schema.
    out.numbers[std::string(kSpeed)] = double(props.speed);
    out.numbers[std::string(kAmplitude)] = double(props.amplitude);
    out.numbers[std::string(kDensity)] = double(props.density);
    out.numbers[std::string(kIntensity)] = double(props.intensity);
    // Empty color props inherit the preset manifest defaults (typed API) or
    // the color supplied by the registry (component manifest data).
    const auto put_color = [&](std::string_view key, const std::string& value) {
        if (!value.empty()) out.colors[std::string(key)] = value;
    };
    put_color(kColorA, props.color_a);
    put_color(kColorB, props.color_b);
    put_color(kColorC, props.color_c);
    put_color(kBackground, props.background);
    return out;
}
}
