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
#include <bamboo/ui/color.hpp>
#include <bamboo/ui/units.hpp>

namespace bamboo {

// One shadow layer. The silhouette comes from the node's own box and radii, so
// any component casts exactly the shape it paints, corners included.
struct ShadowLayer {
    // Direction: dx/dy move the silhouette (the light comes from the opposite
    // side), and the per-axis dispersion below decides which edges it reaches.
    float dx = 0.0f;
    float dy = 6.0f;
    // Softness. 0 = hard edge with a one-pixel AA fringe.
    float blur = 14.0f;
    // Uniform dispersion: + grows the silhouette on every side, - shrinks it.
    float spread = 0.0f;
    // Transparent means "use Theme::shadow_color": no color lives in a
    // component, and switching themes repaints without rebuilding the tree.
    Color color = colors::transparent;
    // Extra dispersion per axis on top of `spread`. A lateral shadow is
    // spread_x > spread_y with dy = 0; one that only reaches up is a negative
    // dy plus spread_y < 0. The silhouette still starts from the node's box.
    float spread_x = 0.0f;
    float spread_y = 0.0f;
    // Core strength: > 1 makes the halo denser without recoloring it. 0 hides
    // it. Distinct from opacity, which dims the whole falloff.
    float intensity = 1.0f;
    // Final alpha multiplier over the color's own alpha.
    float opacity = 1.0f;
};

inline constexpr int kMaxShadowLayers = 4;
// Blur is fill-rate: the halo grows the quad, so it stays bounded.
inline constexpr float kMaxShadowBlur = 128.0f;

// Painted far to near, before the node's own fill.
struct ShadowStack {
    ShadowLayer layers[kMaxShadowLayers]{};
    int count = 0;
};

// How much the silhouette grows on each axis: the uniform spread plus the
// per-axis extras. Radii follow the smaller of the two so corners never stick
// out of the grown box.
inline void shadow_growth(const ShadowLayer& layer, float& gx, float& gy) {
    gx = layer.spread + layer.spread_x;
    gy = layer.spread + layer.spread_y;
}

// How far the instance quad has to grow so the falloff fits inside it. Kept in
// the style layer so the renderer, the shader and the tests share one rule.
inline float shadow_padding(const ShadowLayer& layer) {
    const float blur = layer.blur < 0.0f ? 0.0f : layer.blur;
    const float dx = layer.dx < 0.0f ? -layer.dx : layer.dx;
    const float dy = layer.dy < 0.0f ? -layer.dy : layer.dy;
    float gx = 0.0f;
    float gy = 0.0f;
    shadow_growth(layer, gx, gy);
    const float grow = gx > gy ? gx : gy;
    return 2.0f + blur + dx + dy + (grow > 0.0f ? grow : 0.0f);
}

// Radii follow the silhouette growth; the shader clamps them the same way.
inline Radius4 shadow_radius(const Radius4& radius, float grow) {
    const auto expand = [grow](float r) { return r + grow > 0.0f ? r + grow : 0.0f; };
    return Radius4{expand(radius.tl), expand(radius.tr), expand(radius.br),
                   expand(radius.bl)};
}

} // namespace bamboo
