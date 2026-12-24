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
#include <bamboo/ui/element.hpp>
#include <bamboo/ui/style.hpp>

#include <string_view>
#include <utility>
#include <vector>

namespace bamboo::effects {

// Applies a backdrop blur to an element: everything painted behind it is
// blurred and blended back before its own content. `sigma` is the gaussian
// standard deviation in logical px; the mask fades the effect out vertically
// between `mask_top` and `mask_bottom` (0..1 of the element height). Equal
// mask stops disable the mask.
Element& blur(Element& element, float sigma, float mask_top = 0.0f,
              float mask_bottom = 1.0f);

// Liquid glass: the backdrop behind the element is bent inwards at the rim,
// magnified at the centre, split into colours and tinted, respecting the
// element's rounded corners and clip. Any element can carry it (containers,
// shapes, buttons, inputs); the element's own background should be
// transparent (or translucent) so the glass shows.
Element& liquid_glass(Element& element, const LiquidGlass& params = {},
                      float mask_top = 0.0f, float mask_bottom = 1.0f);

// Film grain + ordered dithering over the element's own painted content
// (background, text and children). Unlike blur/glass this is a post-content
// pass, so it can texture a gradient or a whole card; later siblings are not
// affected. Same parameters as Element::grain / Style::Grain.
Element& grain(Element& element, const Grain& params = {});

// Animated gradient border + glow along the element's outline (a conic
// gradient with an optional travelling bright arc). Post-content and
// capture-free; colors left transparent resolve from the theme.
Element& border_beam(Element& element, const BorderBeam& params = {});

// Vibrancy/material: blur sigma plus saturation, brightness, contrast and an
// optional tint. The iOS/Windows material look over any backdrop.
Element& vibrancy(Element& element, float sigma, const Vibrancy& params = {});

// Applies a data-driven post-process chain (shaders/effects/<id>/effect.json)
// to the element's own painted content (after children), like grain but with
// arbitrary WGSL passes and ping-pong targets. Uniform overrides are validated
// and clamped against the manifest schema.
Element& post_process(Element& element, std::string_view effect_id,
                      const std::vector<std::pair<std::string, double>>& numbers = {},
                      const std::vector<std::pair<std::string, std::string>>& colors = {});

} // namespace bamboo::effects
