#include <bamboo/components/effects/EffectsApi.hpp>

namespace bamboo::effects {

Element& blur(Element& element, float sigma, float mask_top, float mask_bottom) {
    Effect effect;
    effect.kind = EffectKind::Blur;
    effect.blur = sigma;
    effect.mask_top = mask_top;
    effect.mask_bottom = mask_bottom;
    element.effect(effect);
    return element;
}

} // namespace bamboo::effects
