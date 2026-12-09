#include <bamboo/components/effects/EffectsSyntax.hpp>

namespace bamboo::effects::syntax {

EffectProps from_props(const Props& props) {
    EffectProps out;
    out.kind = props.string("kind", out.kind);
    out.blur = static_cast<float>(props.number("blur", out.blur));
    out.mask_top = static_cast<float>(props.number("mask_top", out.mask_top));
    out.mask_bottom = static_cast<float>(props.number("mask_bottom", out.mask_bottom));
    return out;
}

void apply(Element& element, const EffectProps& props) {
    Effect effect;
    effect.kind = props.kind == "blur" ? EffectKind::Blur : EffectKind::None;
    effect.blur = props.blur;
    effect.mask_top = props.mask_top;
    effect.mask_bottom = props.mask_bottom;
    element.effect(effect);
}

} // namespace bamboo::effects::syntax
