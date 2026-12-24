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
#include <bamboo/core/frame.hpp>
#include <bamboo/ui/shadow.hpp>

#include <algorithm>

namespace bamboo::render {

// Shared rectangle helpers + painted-bounds expansion. The retained binding
// engine and the renderer's damage snapshot must agree on how far shadows and
// border beams extend a node, otherwise a partial repaint would clip them.
inline Rect intersect_rect(const Rect& a, const Rect& b) {
    const float x0 = std::max(a.x, b.x);
    const float y0 = std::max(a.y, b.y);
    const float x1 = std::min(a.x + a.w, b.x + b.w);
    const float y1 = std::min(a.y + a.h, b.y + b.h);
    return Rect{x0, y0, std::max(0.0f, x1 - x0), std::max(0.0f, y1 - y0)};
}

inline Rect union_rect(const Rect& a, const Rect& b) {
    const float x0 = std::min(a.x, b.x);
    const float y0 = std::min(a.y, b.y);
    const float x1 = std::max(a.x + a.w, b.x + b.w);
    const float y1 = std::max(a.y + a.h, b.y + b.h);
    return Rect{x0, y0, x1 - x0, y1 - y0};
}

inline Rect style_visual_bounds(const Rect& box, const Style& style) {
    Rect out = box;
    if (style.shadows.count > 0) {
        float pad = 0.0f;
        const int count = std::min(style.shadows.count, kMaxShadowLayers);
        for (int i = 0; i < count; ++i) {
            const ShadowLayer& layer = style.shadows.layers[i];
            pad = std::max(pad, shadow_padding(layer));
        }
        if (pad > 0.0f) {
            out = union_rect(out, Rect{box.x - pad, box.y - pad,
                                       box.w + pad * 2.0f, box.h + pad * 2.0f});
        }
    }
    if (style.effect.enabled() && style.effect.kind == EffectKind::BorderBeam) {
        const BorderBeam& beam = style.effect.border_beam;
        const float pad = std::max(0.0f, beam.width) +
                          std::max(0.0f, beam.glow) * 3.0f + 2.0f;
        out = union_rect(out, Rect{box.x - pad, box.y - pad,
                                   box.w + pad * 2.0f, box.h + pad * 2.0f});
    }
    return out;
}

// Backdrop/output padding of one style's enabled effect, matching the
// renderer's damage expansion. Used by damage propagation and by the scroll
// translation legality check.
inline void style_effect_pads(const Style& st, float node_h, float& capture_pad,
                              float& output_pad) {
    const Effect& eff = st.effect;
    if (!eff.enabled()) return;
    if (eff.kind == EffectKind::Blur || eff.kind == EffectKind::Vibrancy) {
        capture_pad = std::max(capture_pad, std::max(0.0f, eff.blur) * 3.0f + 2.0f);
    } else if (eff.kind == EffectKind::LiquidGlass) {
        const float h = std::max(1.0f, node_h);
        const float unit_css = h / 120.0f;
        const float reached = std::clamp(h * 0.55f, 24.0f, 96.0f);
        capture_pad = std::max(capture_pad, 2.0f * reached + 90.0f * unit_css + 8.0f);
        output_pad = std::max(output_pad, 52.0f * unit_css + 8.0f);
    } else if (eff.kind == EffectKind::Grain) {
        capture_pad = std::max(capture_pad, 2.0f);
    } else if (eff.kind == EffectKind::BorderBeam) {
        output_pad = std::max(output_pad, std::max(0.0f, eff.border_beam.width) +
                                              std::max(0.0f, eff.border_beam.glow) * 3.0f +
                                              2.0f);
    }
}

} // namespace bamboo::render
