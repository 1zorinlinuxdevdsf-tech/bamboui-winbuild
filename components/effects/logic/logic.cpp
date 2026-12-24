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

#include <bamboo/components/effects/EffectsLogic.hpp>

#include <algorithm>
#include <cmath>

namespace bamboo::effects::logic {

EffectProps resolve(EffectProps props) {
    props.blur = std::clamp(props.blur, 0.0f, 64.0f);
    props.mask_top = std::clamp(props.mask_top, 0.0f, 1.0f);
    props.mask_bottom = std::clamp(props.mask_bottom, 0.0f, 1.0f);
    if (props.mask_bottom < props.mask_top) std::swap(props.mask_top, props.mask_bottom);
    props.refraction = std::clamp(props.refraction, -8.0f, 8.0f);
    props.magnify = std::clamp(props.magnify, -0.9f, 2.0f);
    props.dispersion = std::clamp(props.dispersion, 0.0f, 1.0f);
    props.bend_curve = std::clamp(props.bend_curve, 0.25f, 8.0f);
    props.bevel = std::clamp(props.bevel, 0.0f, 64.0f);
    props.tint = std::clamp(props.tint, 0.0f, 1.0f);
    props.saturation = std::clamp(props.saturation, 0.0f, 3.0f);
    props.rim = std::clamp(props.rim, 0.0f, 4.0f);
    props.fresnel = std::clamp(props.fresnel, 0.0f, 4.0f);
    props.light = std::clamp(props.light, 0.0f, 4.0f);
    props.mirror = std::clamp(props.mirror, 0.0f, 4.0f);
    props.shadow = std::clamp(props.shadow, 0.0f, 4.0f);
    props.intensity = std::clamp(props.intensity, 0.0f, 1.0f);
    props.grain_scale = std::clamp(props.grain_scale, 0.5f, 8.0f);
    props.dither = std::clamp(props.dither, 0.0f, 1.0f);
    props.speed = std::clamp(props.speed, 0.0f, 8.0f);
    props.border_width = std::clamp(props.border_width, 0.0f, 32.0f);
    props.glow = std::clamp(props.glow, 0.0f, 128.0f);
    props.glow_strength = std::clamp(props.glow_strength, 0.0f, 4.0f);
    props.beam_speed = std::clamp(props.beam_speed, 0.0f, 8.0f);
    props.beam_softness = std::clamp(props.beam_softness, 0.02f, 3.14f);
    props.beam_amount = std::clamp(props.beam_amount, 0.0f, 1.0f);
    props.vibrancy_saturation = std::clamp(props.vibrancy_saturation, 0.0f, 4.0f);
    props.vibrancy_brightness = std::clamp(props.vibrancy_brightness, 0.0f, 2.0f);
    props.vibrancy_contrast = std::clamp(props.vibrancy_contrast, 0.0f, 4.0f);
    props.vibrancy_tint_opacity = std::clamp(props.vibrancy_tint_opacity, 0.0f, 1.0f);
    props.beam_angle = std::fmod(props.beam_angle, 360.0f);
    if (props.beam_angle < 0.0f) props.beam_angle += 360.0f;
    props.light_angle = std::fmod(props.light_angle, 360.0f);
    if (props.light_angle < 0.0f) props.light_angle += 360.0f;
    return props;
}

} // namespace bamboo::effects::logic
