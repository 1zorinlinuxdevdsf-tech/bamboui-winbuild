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
#include <bamboo/components/shiny_text/ShinyTextApi.hpp>
namespace {
using namespace bamboo;
Element build_shiny_text(Ui& ui, const Props& p) {
    shinytext::ShinyTextProps props;
    props.text = p.string("text", props.text);
    props.color = p.string("color", props.color);
    props.shine_color = p.string("shine_color", props.shine_color);
    props.speed = float(p.number("speed", props.speed));
    props.delay = float(p.number("delay", props.delay));
    props.angle = float(p.number("angle", props.angle));
    props.shine_width = float(p.number("shine_width", props.shine_width));
    props.softness = float(p.number("softness", props.softness));
    props.bands = int(p.number("bands", props.bands));
    props.glow = float(p.number("glow", props.glow));
    props.direction = p.string("direction", props.direction);
    props.easing = p.string("easing", props.easing);
    props.trigger = p.string("trigger", props.trigger);
    props.yoyo = p.boolean("yoyo", props.yoyo);
    props.follow_pointer = p.boolean("follow_pointer", props.follow_pointer);
    props.pause_on_hover = p.boolean("pause_on_hover", props.pause_on_hover);
    props.disabled = p.boolean("disabled", props.disabled);
    props.size = float(p.number("size", props.size));
    props.bold = p.boolean("bold", props.bold);
    props.paint_hz = float(p.number("paint_hz", props.paint_hz));
    return shinytext::build(props, &ui);
}
}
BAMBOO_COMPONENT_ENTRY(shiny_text, build_shiny_text)
