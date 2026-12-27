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

#include <bamboo/components/slider/SliderSyntax.hpp>

namespace bamboo::slider::syntax {

void apply_layout(Element& el, float width, float height, float opacity) {
    el.w(px(width))
        .h(px(height))
        .shrink(0.0f)
        .opacity(opacity);
}

void apply(Element& el, const SliderProps& props) {
    apply_layout(el, props.width, props.height, props.disabled ? 0.55f : 1.0f);
}

void apply_paint(Style& s, const logic::ResolvedPaint& paint) {
    if (paint.has_background) s.bg = paint.background;
    if (paint.has_border_color) s.border_color = paint.border_color;
    if (paint.has_text_color) s.text_color = paint.text_color;
    if (paint.has_border_width) s.border_width = paint.border_width;
    if (paint.has_radius) {
        if (paint.radius.tl >= 0.0f) s.radius.tl = paint.radius.tl;
        if (paint.radius.tr >= 0.0f) s.radius.tr = paint.radius.tr;
        if (paint.radius.br >= 0.0f) s.radius.br = paint.radius.br;
        if (paint.radius.bl >= 0.0f) s.radius.bl = paint.radius.bl;
    }
    if (paint.has_shadow) s.shadows = paint.shadows;
    if (paint.has_border_gradient) s.border_gradient = paint.border_gradient;
    if (paint.has_background_gradient) s.gradient = paint.background_gradient;
    if (paint.has_beam) {
        s.effect.kind = EffectKind::BorderBeam;
        s.effect.border_beam = paint.beam;
    }
    if (paint.has_opacity) s.opacity = paint.opacity;
    if (paint.has_clip_path) s.clip_path = paint.clip_path;
}

void apply_paint(Style& s, const logic::ResolvedPartStyle& part,
                 const logic::ResolvedPaint* state) {
    apply_paint(s, part.base);
    if (state) apply_paint(s, *state);
}

} // namespace bamboo::slider::syntax
