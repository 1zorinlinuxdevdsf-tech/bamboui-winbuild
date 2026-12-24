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
#include <bamboo/anim/CssAnimation.hpp>
#include <bamboo/anim/CssEffect.hpp>
#include <bamboo/anim/CssProperties.hpp>
#include <bamboo/core/frame.hpp>

#include <map>
#include <span>

namespace bamboo::anim {

// Layout channel sampling for CSS animation layers. Paint channels stay on the
// zero-layout path in CssEffect; this module isolates the properties that
// change boxes, resolves auto width/height against the measured intrinsic
// size, and writes them into Style before layout.

[[nodiscard]] bool css_property_affects_layout(CssProperty property);
[[nodiscard]] bool css_animation_has_layout(const CssAnimationData& data);
[[nodiscard]] bool css_layers_have_layout(std::span<const CssLayer> layers);

// Captures/restores the layout fields a CSS layer may overwrite so fill: none
// and replace composition always see the style the component built.
[[nodiscard]] CssBaseLayout capture_css_layout_base(const Node& node);
void restore_css_layout_base(Style& style, const CssBaseLayout& base);
[[nodiscard]] bool style_layout_equal(const Style& a, const Style& b);

// Samples the layout channels of all layers, composing them exactly like
// apply_css_layers, and writes them into `style`. The measurement context
// supplies intrinsic sizes for auto keyframes and containing-block references.
struct CssLayoutSampleResult {
    Style style{};
    std::map<CssProperty, CssValue> values;
    bool any_active = false;
    bool any_applied = false;
    bool has_layout = false;
    bool auto_applied = false;
};

[[nodiscard]] CssLayoutSampleResult sample_css_layout_layers(
    std::span<const CssLayer> layers, const Style& base_style,
    const CssLengthContext& context, float base_w = 0.0f, float base_h = 0.0f);

// Builds the length context for a node from its current measured box. auto_w
// and auto_h are the intrinsic target sizes (measured with the base auto
// style); reference sizes are the containing block's content box.
[[nodiscard]] CssLengthContext css_length_context_for_node(const Frame& frame, NodeId id);

// Copies only the layout fields of src into dst (leaving paint animation
// samples on dst intact).
void copy_css_layout_properties(Style& dst, const Style& src);

// True when the layers animate a property that changes how the parent flow
// distributes siblings (flex-basis/grow/shrink or margin).
[[nodiscard]] bool css_layers_need_parent_relayout(std::span<const CssLayer> layers);

// True when the property set includes an auto width/height keyframe, in which
// case the host must re-measure before sampling that layer's beginning.
[[nodiscard]] bool css_layers_need_auto_measure(std::span<const CssLayer> layers);

} // namespace bamboo::anim
