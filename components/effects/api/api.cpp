// Copyright 2026 BamboUI Contributors
//
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
//
//     http://www.apache.org/licenses/LICENSE-2.0
//
// Unless required by applicable law or agreed to in writing, software
// distributed under the License is distributed on an "AS IS" BASIS,
// WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
// See the License for the specific language governing permissions and
// limitations under the License.
//
// SPDX-License-Identifier: Apache-2.0

#include <bamboo/components/effects/EffectsApi.hpp>

#include <bamboo/effects/PostEffectChain.hpp>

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

Element& liquid_glass(Element& element, const LiquidGlass& params, float mask_top,
                      float mask_bottom) {
    Effect effect;
    effect.kind = EffectKind::LiquidGlass;
    effect.blur = params.blur;
    effect.mask_top = mask_top;
    effect.mask_bottom = mask_bottom;
    effect.glass = params;
    element.effect(effect);
    return element;
}

Element& grain(Element& element, const Grain& params) {
    Effect effect;
    effect.kind = EffectKind::Grain;
    effect.grain = params;
    element.effect(effect);
    return element;
}

Element& border_beam(Element& element, const BorderBeam& params) {
    Effect effect;
    effect.kind = EffectKind::BorderBeam;
    effect.border_beam = params;
    element.effect(effect);
    return element;
}

Element& vibrancy(Element& element, float sigma, const Vibrancy& params) {
    Effect effect;
    effect.kind = EffectKind::Vibrancy;
    effect.blur = sigma;
    effect.vibrancy = params;
    element.effect(effect);
    return element;
}

Element& post_process(Element& element, std::string_view effect_id,
                      const std::vector<std::pair<std::string, double>>& numbers,
                      const std::vector<std::pair<std::string, std::string>>& colors) {
    return element.effect(effects::make_post_effect(effect_id, numbers, colors));
}

} // namespace bamboo::effects
