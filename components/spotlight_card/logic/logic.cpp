#include <bamboo/components/spotlight_card/SpotlightCardLogic.hpp>
#include <bamboo/components/shader_surface/ShaderSurfaceTypes.hpp>
#include <bamboo/ui/theme.hpp>
#include <algorithm>

namespace bamboo::spotlightcard::logic {
namespace {
constexpr float kPercentScale = 100.0f;
constexpr float kMidStop = 0.45f;
constexpr float kMidAlphaFactor = 90.0f;
constexpr float kFullAlpha = 255.0f;
} // namespace

Gradient light_gradient(float px, float py, float width, float height, float size,
                        float intensity, Color color, float presence) {
    Gradient g;
    g.enabled = true;
    g.kind = GradientKind::Radial;
    const float w = std::max(1.0f, width);
    const float h = std::max(1.0f, height);
    g.radial_cx = std::clamp(px / w, -0.5f, 1.5f) * kPercentScale;
    g.radial_cy = std::clamp(py / h, -0.5f, 1.5f) * kPercentScale;
    const float radius = std::max(1.0f, size);
    g.radial_rx = radius / w * kPercentScale;
    g.radial_ry = radius / h * kPercentScale;
    g.stop_count = 3;
    Color core = color;
    core.a = uint8_t(std::clamp(intensity * kFullAlpha, 0.0f, kFullAlpha));
    Color mid = color;
    mid.a = uint8_t(std::clamp(intensity * kMidAlphaFactor, 0.0f, kFullAlpha));
    Color edge = color;
    edge.a = 0;
    g.stops[0] = {core, 0.0f, true};
    g.stops[1] = {mid, kMidStop, true};
    g.stops[2] = {edge, 1.0f, true};
    g.from = core;
    g.to = edge;
    g.angle = presence;
    return g;
}
}
