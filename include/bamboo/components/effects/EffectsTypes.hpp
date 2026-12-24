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

#pragma once
#include <string>

namespace bamboo::effects {

// Data of one effects node. The component is the declarative face of
// Style::effect: it turns props into the backdrop effect the renderer runs.
struct EffectProps {
    std::string kind = "blur";
    // Gaussian standard deviation, logical px (blur kind, or glass frost).
    float blur = 8.0f;
    // Vertical mask over the node box, 0..1 of its height.
    float mask_top = 0.0f;
    float mask_bottom = 1.0f;
    // Liquid glass optics.
    float refraction = 1.0f;
    float magnify = 0.0f;
    float dispersion = 0.12f;
    float bend_curve = 1.6f;
    float bevel = 0.0f;
    float tint = 0.6f;
    std::string tint_color = "";  // empty = white/black from the page
    float saturation = 1.0f;
    float rim = 1.0f;
    float fresnel = 1.0f;
    float light = 1.0f;
    float light_angle = 270.0f;
    bool cursor_light = true;
    float mirror = 1.0f;
    float shadow = 1.0f;
    float opacity = 1.0f;
    // Grain / dithering (kind == "grain").
    float intensity = 0.06f;
    float grain_scale = 1.0f;
    float dither = 0.0f;
    float speed = 0.0f;
    // Border beam / gradient border (kind == "border_beam").
    float border_width = 1.5f;
    float glow = 8.0f;
    float glow_strength = 0.5f;
    float beam_speed = 0.35f;
    float beam_angle = 0.0f;
    float beam_softness = 0.35f;
    float beam_amount = 0.8f;
    std::string beam_from = ""; // hex; empty = theme automatic
    std::string beam_to = "";   // hex; empty = theme automatic
    // Vibrancy / material (kind == "vibrancy"). Prefixed because the glass
    // owns "tint"/"saturation" with different defaults.
    float vibrancy_saturation = 1.8f;
    float vibrancy_brightness = 1.0f;
    float vibrancy_contrast = 1.0f;
    std::string vibrancy_tint = ""; // hex; empty = no tint
    float vibrancy_tint_opacity = 0.0f;
    // Data-driven post-process chain (shaders/effects/<id>/effect.json).
    std::string custom_effect{};
    // Optional JSON object overriding manifest uniforms: {"threshold": 0.4,
    // "tint": "#ff8844"}.
    std::string custom_params{};
};

} // namespace bamboo::effects
