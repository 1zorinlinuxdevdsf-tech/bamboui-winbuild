#include <bamboo/components/tilted_card/TiltedCardApi.hpp>
#include <bamboo/components/tilted_card/TiltedCardLogic.hpp>
#include <bamboo/components/shader_surface/ShaderSurfaceTypes.hpp>
#include <bamboo/ui/theme.hpp>
#include <algorithm>

namespace bamboo::tiltedcard {

void TiltedCardState::move(float x, float y, float width, float height) {
    const float w = std::max(1.0f, width);
    const float h = std::max(1.0f, height);
    const float nx = std::clamp(x / w * 2.0f - 1.0f, -1.0f, 1.0f);
    const float ny = std::clamp(y / h * 2.0f - 1.0f, -1.0f, 1.0f);
    rotate_x.set(-ny * max_tilt);
    rotate_y.set(-nx * max_tilt);
    scale.set(hover_scale);
    lift.set(6.0f);
    glare.set(1.0f);
    glare_x.set(std::clamp(x / w * 100.0f, 0.0f, 100.0f));
    glare_y.set(std::clamp(y / h * 100.0f, 0.0f, 100.0f));
}

void TiltedCardState::leave() {
    rotate_x.set(0.0f);
    rotate_y.set(0.0f);
    scale.set(1.0f);
    lift.set(0.0f);
    glare.set(0.0f);
}

TiltedCardBuild build_with_state(const TiltedCardProps& props) {
    const Theme& th = Theme::current();
    auto state = std::make_shared<TiltedCardState>();
    state->max_tilt = std::clamp(props.max_tilt, 0.0f, 60.0f);
    state->hover_scale = std::max(0.5f, props.scale_hover);
    const float radius = props.radius < 0.0f ? th.radius_md : props.radius;
    const Color surface = shadersurface::resolve_color(props.surface, th.surface);
    const Color border = shadersurface::resolve_color(props.border_color, th.border);
    const Color title_c = shadersurface::resolve_color(props.title_color, th.fg);
    const Color sub_c = shadersurface::resolve_color(props.subtitle_color, th.fg_muted);

    Element card = div();
    card.w(px(std::max(0.0f, props.width)))
        .h(px(std::max(0.0f, props.height)))
        .rounded(radius)
        .bg(surface)
        .border(1.0f, border)
        .clip()
        .shadow_md();
    card.cursor(Cursor::Hand);

    auto paint_tilt = [props, state](Style& s) {
        logic::apply_tilt_style(s, props, *state);
    };
    card.bind_style(paint_tilt,
                    {&state->rotate_x, &state->rotate_y, &state->scale, &state->lift});

    Element content = div();
    content.flex_col().gap(6.0f).p(std::max(0.0f, props.padding));
    content.w(pct(100.0f)).h(pct(100.0f));
    Element title = text(props.title);
    title.text_size(std::max(6.0f, props.title_size))
        .font_weight(FontWeight::SemiBold)
        .text_color(title_c)
        .text_selectable(false)
        .text_wrap(TextWrap::NoWrap).line_clamp(1);
    content.child(title);
    if (!props.subtitle.empty()) {
        Element sub = text(props.subtitle);
        sub.text_size(std::max(6.0f, props.subtitle_size))
            .text_color(sub_c)
            .text_selectable(false)
            .leading(1.3f);
        content.child(sub);
    }
    card.child(content);

    Element glare = div();
    glare.absolute().left(0).top(0).w(px(props.width)).h(px(props.height)).ignore_pointer();
    auto paint_glare = [props, state](Style& s) {
        logic::apply_glare_style(s, props, *state);
    };
    glare.bind_style(paint_glare,
                     {&state->glare, &state->glare_x, &state->glare_y});
    Style initial;
    paint_glare(initial);
    {
        Node& n = detail::frame().node(glare.id());
        n.style.gradient = initial.gradient;
        n.style.opacity = initial.opacity;
        n.style.bg = initial.bg;
    }
    // Glare sits above the content but inside the card clip.
    card.child(glare);

    const float w = props.width, h = props.height;
    card.on_hover_move([state, w, h](float x, float y) { state->move(x, y, w, h); });
    card.on_hover_leave([state]() { state->leave(); });
    return {card, state};
}

Element build(const TiltedCardProps& props) { return build_with_state(props).element; }

} // namespace bamboo::tiltedcard
