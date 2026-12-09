#pragma once
#include <bamboo/components/effects/EffectsTypes.hpp>

namespace bamboo::effects::logic {

// Clamps the props into the range the renderer understands. Pure: no frame,
// no GPU, unit-testable.
EffectProps resolve(EffectProps props);

} // namespace bamboo::effects::logic
