#include <bamboo/components/tilted_card/TiltedCardLogic.hpp>
#include <bamboo/components/tilted_card/TiltedCardApi.hpp>
#include <bamboo/components/shader_surface/ShaderSurfaceTypes.hpp>
#include <bamboo/ui/theme.hpp>
#include <algorithm>

namespace bamboo::tiltedcard::logic {

namespace {
constexpr float kGlareRadiusXPercent = 62.0f;
constexpr float kGlareRadiusYPercent = 70.0f;
constexpr float kGlareAlphaMax = 210.0f;
} // namespace

void apply_tilt_style(Style& style, const TiltedCardProps& props, const TiltedCardState& state) {
    style.anim_rotate_x_deg = state.rotate_x.get();
    style.anim_rotate_y_deg = state.rotate_y.get();
    style.anim_perspective_px = std::max(1.0f, props.perspective);
    style.anim_scale = state.scale.get();
    style.anim_translate_z = state.lift.get();
}

void apply_glare_style(Style& style, const TiltedCardProps& props, const TiltedCardState& state) {
    const Theme& th = Theme::current();
    const Color glare_color = shadersurface::resolve_color(props.glare_color, th.fg);
    const float amount = std::clamp(props.glare, 0.0f, 1.0f) *
                         std::clamp(state.glare.get(), 0.0f, 1.0f);
    Gradient g;
    g.enabled = true;
    g.kind = GradientKind::Radial;
    g.radial_cx = std::clamp(state.glare_x.get(), 0.0f, 100.0f);
    g.radial_cy = std::clamp(state.glare_y.get(), 0.0f, 100.0f);
    g.radial_rx = kGlareRadiusXPercent;
    g.radial_ry = kGlareRadiusYPercent;
    Color core = glare_color;
    core.a = uint8_t(std::clamp(amount * kGlareAlphaMax, 0.0f, 255.0f));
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
}

} // namespace bamboo::tiltedcard::logic
