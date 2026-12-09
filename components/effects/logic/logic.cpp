#include <bamboo/components/effects/EffectsLogic.hpp>

#include <algorithm>

namespace bamboo::effects::logic {

EffectProps resolve(EffectProps props) {
    props.blur = std::clamp(props.blur, 0.0f, 64.0f);
    props.mask_top = std::clamp(props.mask_top, 0.0f, 1.0f);
    props.mask_bottom = std::clamp(props.mask_bottom, 0.0f, 1.0f);
    if (props.mask_bottom < props.mask_top) std::swap(props.mask_top, props.mask_bottom);
    return props;
}

} // namespace bamboo::effects::logic
