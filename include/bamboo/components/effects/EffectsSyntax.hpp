#pragma once
#include <bamboo/components/effects/EffectsTypes.hpp>
#include <bamboo/component/props.hpp>
#include <bamboo/ui/element.hpp>

namespace bamboo::effects::syntax {

// Reads the registry props bag into the component's own struct.
EffectProps from_props(const Props& props);

// Writes the effect into the element's style (whatever kind it is).
void apply(Element& element, const EffectProps& props);

} // namespace bamboo::effects::syntax
