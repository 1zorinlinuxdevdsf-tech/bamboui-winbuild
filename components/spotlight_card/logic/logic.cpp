#include <bamboo/components/spotlight_card/SpotlightCardLogic.hpp>
#include <bamboo/components/shader_surface/ShaderSurfaceTypes.hpp>
#include <bamboo/ui/theme.hpp>
#include <algorithm>
#include <array>

namespace bamboo::spotlightcard::logic {
Color parse_or(const std::string& text, Color fallback) {
    if (text.empty()) return fallback;
    std::array<float, 4> v{};
    if (!shadersurface::resolve_color_text(text, v)) return fallback;
    return Color{uint8_t(std::clamp(v[0] * 255.0f + 0.5f, 0.0f, 255.0f)),
                 uint8_t(std::clamp(v[1] * 255.0f + 0.5f, 0.0f, 255.0f)),
                 uint8_t(std::clamp(v[2] * 255.0f + 0.5f, 0.0f, 255.0f)),
                 uint8_t(std::clamp(v[3] * 255.0f + 0.5f, 0.0f, 255.0f))};
}
Gradient light_gradient(float px, float py, float width, float height, float size,
                        float intensity, Color color, float presence) {
    Gradient g;
    g.enabled = true;
    g.kind = GradientKind::Radial;
    const float w = std::max(1.0f, width);
    const float h = std::max(1.0f, height);
    g.radial_cx = std::clamp(px / w, -0.5f, 1.5f) * 100.0f;
    g.radial_cy = std::clamp(py / h, -0.5f, 1.5f) * 100.0f;
    const float radius = std::max(1.0f, size);
    g.radial_rx = radius / w * 100.0f;
    g.radial_ry = radius / h * 100.0f;
    g.stop_count = 3;
    Color core = color;
    core.a = uint8_t(std::clamp(intensity * 255.0f, 0.0f, 255.0f));
    Color mid = color;
    mid.a = uint8_t(std::clamp(intensity * 90.0f, 0.0f, 255.0f));
    Color edge = color;
    edge.a = 0;
    g.stops[0] = {core, 0.0f, true};
    g.stops[1] = {mid, 0.45f, true};
    g.stops[2] = {edge, 1.0f, true};
    g.from = core;
    g.to = edge;
    g.angle = presence;
    return g;
}
}
