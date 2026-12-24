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

#include <bamboo/component/entry.hpp>
#include <bamboo/components/tilted_card/TiltedCardApi.hpp>
namespace {
using namespace bamboo;
Element build_tilted_card(Ui& ui, const Props& p) {
    tiltedcard::TiltedCardProps props;
    props.container_width = float(p.number("container_width", props.container_width));
    props.container_height = float(p.number("container_height", props.container_height));
    props.image_width = float(p.number("image_width", props.image_width));
    props.image_height = float(p.number("image_height", props.image_height));
    props.caption_text = p.string("caption_text", props.caption_text);
    props.scale_on_hover = float(p.number("scale_on_hover", props.scale_on_hover));
    props.rotate_amplitude = float(p.number("rotate_amplitude", props.rotate_amplitude));
    props.show_tooltip = p.boolean("show_tooltip", props.show_tooltip);
    props.radius = float(p.number("radius", props.radius));
    props.perspective = float(p.number("perspective", props.perspective));
    props.smoothness = float(p.number("smoothness", props.smoothness));
    props.glare = float(p.number("glare", props.glare));
    props.glare_color = p.string("glare_color", props.glare_color);
    props.shadow = float(p.number("shadow", props.shadow));
    props.parallax = float(p.number("parallax", props.parallax));
    props.axis = p.string("axis", props.axis);
    props.reverse = p.boolean("reverse", props.reverse);
    props.floating = p.boolean("floating", props.floating);
    props.intro = p.boolean("intro", props.intro);
    props.title = p.string("title", props.title);
    props.subtitle = p.string("subtitle", props.subtitle);
    props.padding = float(p.number("padding", props.padding));
    props.title_size = float(p.number("title_size", props.title_size));
    props.subtitle_size = float(p.number("subtitle_size", props.subtitle_size));
    props.surface = p.string("surface", props.surface);
    props.title_color = p.string("title_color", props.title_color);
    props.subtitle_color = p.string("subtitle_color", props.subtitle_color);
    props.border_color = p.string("border_color", props.border_color);
    props.paused = p.boolean("paused", props.paused);
    // Legacy alias mapping from the previous approximation.
    if (p.number("width", -1.0) >= 0.0) props.container_width = float(p.number("width", 0.0));
    if (p.number("height", -1.0) >= 0.0) props.container_height = float(p.number("height", 0.0));
    if (p.number("max_tilt", -1.0) >= 0.0) props.rotate_amplitude = float(p.number("max_tilt", 0.0));
    if (p.number("scale_hover", -1.0) >= 0.0) props.scale_on_hover = float(p.number("scale_hover", 0.0));
    return tiltedcard::build(props, &ui);
}
}
BAMBOO_COMPONENT_ENTRY(tilted_card, build_tilted_card)
