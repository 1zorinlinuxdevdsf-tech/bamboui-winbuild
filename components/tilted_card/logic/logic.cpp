#include <bamboo/components/tilted_card/TiltedCardLogic.hpp>
#include <bamboo/components/tilted_card/TiltedCardApi.hpp>
#include <bamboo/components/shader_surface/ShaderSurfaceTypes.hpp>
#include <bamboo/ui/theme.hpp>
#include <algorithm>
#include <array>

namespace bamboo::tiltedcard::logic {

Color parse_or(const std::string& text, Color fallback) {
    if (text.empty()) return fallback;
    std::array<float, 4> v{};
    if (!shadersurface::resolve_color_text(text, v)) return fallback;
    return Color{uint8_t(std::clamp(v[0] * 255.0f + 0.5f, 0.0f, 255.0f)),
                 uint8_t(std::clamp(v[1] * 255.0f + 0.5f, 0.0f, 255.0f)),
                 uint8_t(std::clamp(v[2] * 255.0f + 0.5f, 0.0f, 255.0f)),
                 uint8_t(std::clamp(v[3] * 255.0f + 0.5f, 0.0f, 255.0f))};
}

void apply_tilt_style(Style& style, const TiltedCardProps& props, const TiltedCardState& state) {
    style.anim_rotate_x_deg = state.rotate_x.get();
    style.anim_rotate_y_deg = state.rotate_y.get();
    style.anim_perspective_px = std::max(1.0f, props.perspective);
    style.anim_scale = state.scale.get();
    style.anim_translate_z = state.lift.get();
}

void apply_glare_style(Style& style, const TiltedCardProps& props, const TiltedCardState& state) {
    const Theme& th = Theme::current();
    const Color glare_color = parse_or(props.glare_color, colors::white);
    const float amount = std::clamp(props.glare, 0.0f, 1.0f) *
                         std::clamp(state.glare.get(), 0.0f, 1.0f);
    Gradient g;
    g.enabled = true;
    g.kind = GradientKind::Radial;
    g.radial_cx = std::clamp(state.glare_x.get(), 0.0f, 100.0f);
    g.radial_cy = std::clamp(state.glare_y.get(), 0.0f, 100.0f);
    g.radial_rx = 62.0f;
    g.radial_ry = 70.0f;
    Color core = glare_color;
    core.a = uint8_t(std::clamp(amount * 210.0f, 0.0f, 255.0f));
    Color edge = glare_color;
    edge.a = 0;
    g.stop_count = 2;
    g.stops[0] = {core, 0.0f, true};
    g.stops[1] = {edge, 1.0f, true};
    g.from = core;
    g.to = edge;
    style.gradient = g;
    style.bg = colors::transparent;
    style.opacity = amount > 0.001f ? 1.0f : 0.0f;
    (void)th;
}

} // namespace bamboo::tiltedcard::logic
