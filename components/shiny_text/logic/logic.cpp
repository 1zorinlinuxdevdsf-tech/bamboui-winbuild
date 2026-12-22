#include <bamboo/components/shiny_text/ShinyTextApi.hpp>
#include <bamboo/components/shader_surface/ShaderSurfaceTypes.hpp>
#include <bamboo/anim/anim.hpp>
#include <bamboo/anim/Motion.hpp>
#include <bamboo/core/app.hpp>
#include <bamboo/core/log.hpp>

#include <algorithm>
#include <array>

namespace bamboo::shinytext {
namespace {
Color to_color(const std::string& text, Color fallback) {
    std::array<float, 4> v{};
    if (!shadersurface::resolve_color_text(text, v)) return fallback;
    return Color{uint8_t(std::clamp(v[0] * 255.0f + 0.5f, 0.0f, 255.0f)),
                 uint8_t(std::clamp(v[1] * 255.0f + 0.5f, 0.0f, 255.0f)),
                 uint8_t(std::clamp(v[2] * 255.0f + 0.5f, 0.0f, 255.0f)),
                 uint8_t(std::clamp(v[3] * 255.0f + 0.5f, 0.0f, 255.0f))};
}
} // namespace

Gradient initial_gradient(const ShinyTextProps& props) {
    Color base = to_color(props.color, rgb(0xb5b5b5));
    Color shine = to_color(props.shine_color, rgb(0xffffff));
    Gradient g;
    g.enabled = true;
    g.kind = GradientKind::Linear;
    g.angle = props.angle;
    g.stop_count = 4;
    g.stops[0] = {base, 0.0f, true};
    g.stops[1] = {shine, 0.22f, true};
    g.stops[2] = {base, 0.48f, true};
    g.stops[3] = {base, 1.0f, true};
    g.from = base;
    g.to = base;
    return g;
}

Element build(const ShinyTextProps& props, Ui* ui) {
    Element el = text(props.text);
    el.text_size(std::max(6.0f, props.size))
        .font_weight(props.bold ? FontWeight::Bold : FontWeight::Regular)
        .text_selectable(false)
        .leading(1.15f)
        .text_wrap(TextWrap::NoWrap)
        .line_clamp(1);
    el.text_gradient(initial_gradient(props));
    if (props.animated) {
        el.text_color(colors::transparent);
        if (ui && ui->anim().live() &&
            ui->anim().clip("shiny_text/loop/shine") != nullptr) {
            anim::motion_loop(*ui, el, "shiny_text", "loop", "shiny_text/loop/shine");
        }
    } else {
        el.disable_text_gradient();
        el.text_color(to_color(props.color, rgb(0xb5b5b5)));
    }
    return el;
}

} // namespace bamboo::shinytext
