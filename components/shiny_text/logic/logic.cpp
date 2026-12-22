#include <bamboo/components/shiny_text/ShinyTextApi.hpp>
#include <bamboo/components/shader_surface/ShaderSurfaceTypes.hpp>
#include <bamboo/anim/anim.hpp>
#include <bamboo/anim/Motion.hpp>
#include <bamboo/core/app.hpp>
#include <bamboo/ui/theme.hpp>

#include <algorithm>
#include <string>

namespace bamboo::shinytext {
using namespace bamboo::shinytext::contract;

Gradient initial_gradient(const ShinyTextProps& props) {
    // Empty/invalid color props resolve with Theme tokens (empty string is
    // the repo convention for "use the active theme"); the registry supplies
    // the manifest defaults as explicit prop values.
    const Theme& th = Theme::current();
    const Color base = shadersurface::resolve_color(props.color, th.fg_muted);
    const Color shine = shadersurface::resolve_color(props.shine_color, th.fg);
    Gradient g;
    g.enabled = true;
    g.kind = GradientKind::Linear;
    g.angle = props.angle;
    g.stop_count = 4;
    g.stops[0] = {base, kShineStopStart, true};
    g.stops[1] = {shine, kShineStopPeak, true};
    g.stops[2] = {base, kShineStopTail, true};
    g.stops[3] = {base, kShineStopEnd, true};
    g.from = base;
    g.to = base;
    return g;
}

Element build(const ShinyTextProps& props, Ui* ui) {
    Element el = text(props.text);
    el.text_size(std::max(kMinFontSize, props.size))
        .font_weight(props.bold ? FontWeight::Bold : FontWeight::Regular)
        .text_selectable(false)
        .leading(kLeading)
        .text_wrap(TextWrap::NoWrap)
        .line_clamp(1);
    el.text_gradient(initial_gradient(props));
    if (props.animated) {
        el.text_color(colors::transparent);
        if (ui && ui->anim().live() &&
            ui->anim().clip(std::string(kShineClipId)) != nullptr) {
            anim::motion_loop(*ui, el, std::string(kComponentId), std::string(kLoopRole),
                              std::string(kShineClipId));
        }
    } else {
        el.disable_text_gradient();
        el.text_color(shadersurface::resolve_color(props.color, Theme::current().fg_muted));
    }
    return el;
}

} // namespace bamboo::shinytext
