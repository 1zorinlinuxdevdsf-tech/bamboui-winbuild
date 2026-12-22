#include <bamboo/components/spotlight_card/SpotlightCardApi.hpp>
#include <bamboo/components/spotlight_card/SpotlightCardLogic.hpp>
#include <bamboo/components/shader_surface/ShaderSurfaceTypes.hpp>
#include <bamboo/ui/element.hpp>
#include <bamboo/ui/theme.hpp>
#include <algorithm>

namespace bamboo::spotlightcard {
using shadersurface::resolve_color;

void SpotlightCardState::move(float x, float y, float width, float height) {
    px.set(std::clamp(x, 0.0f, std::max(1.0f, width)));
    py.set(std::clamp(y, 0.0f, std::max(1.0f, height)));
    presence.set(1.0f);
}

SpotlightCardBuild build_with_state(const SpotlightCardProps& props) {
    const Theme& th = Theme::current();
    auto state = std::make_shared<SpotlightCardState>();
    state->px.set(props.width * 0.5f);
    state->py.set(props.height * 0.5f);
    const float radius = props.radius < 0.0f ? th.radius_md : props.radius;
    const Color surface = resolve_color(props.surface, th.surface);
    const Color border = resolve_color(props.border_color, th.border);
    const Color spot = resolve_color(props.spotlight_color, th.primary);
    const Color title_c = resolve_color(props.title_color, th.fg);
    const Color sub_c = resolve_color(props.subtitle_color, th.fg_muted);

    Element card = div();
    card.w(px(std::max(0.0f, props.width)))
        .h(px(std::max(0.0f, props.height)))
        .rounded(radius)
        .bg(surface)
        .border(1.0f, border)
        .clip()
        .shadow_md();
    card.cursor(Cursor::Hand);

    Element light = div();
    light.absolute().left(0).top(0).w(px(props.width)).h(px(props.height))
        .ignore_pointer();
    const Color spot_color = spot;
    const float intensity = std::clamp(props.intensity, 0.0f, 1.0f);
    const float size = std::max(20.0f, props.spotlight_size);
    const float w = props.width, h = props.height;
    auto paint_light = [state, w, h, size, intensity, spot_color](Style& s) {
        s.bg = colors::transparent;
        s.gradient = logic::light_gradient(state->px.get(), state->py.get(), w, h, size,
                                           intensity, spot_color, state->presence.get());
        s.opacity = 0.25f + 0.75f * std::clamp(state->presence.get(), 0.0f, 1.0f);
    };
    Style initial;
    paint_light(initial);
    light.bg(initial.bg).opacity(initial.opacity);
    {
        Node& node = detail::frame().node(light.id());
        node.style.gradient = initial.gradient;
    }
    light.bind_style(paint_light, {&state->px, &state->py, &state->presence});
    card.child(light);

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

    card.on_hover_move([state, w, h](float x, float y) { state->move(x, y, w, h); });
    card.on_hover_enter([state]() { state->enter(); });
    card.on_hover_leave([state]() { state->leave(); });
    return {card, state};
}

Element build(const SpotlightCardProps& props) { return build_with_state(props).element; }

} // namespace bamboo::spotlightcard
