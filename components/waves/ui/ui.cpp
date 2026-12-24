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
#include <bamboo/components/waves/WavesApi.hpp>
namespace {
using namespace bamboo;
Element build_waves(Ui&, const Props& p) {
    waves::WavesProps o;
    o.width = float(p.number("width", o.width));
    o.height = float(p.number("height", o.height));
    o.radius = float(p.number("radius", o.radius));
    o.opacity = float(p.number("opacity", o.opacity));
    o.paint_hz = float(p.number("paint_hz", o.paint_hz));
    o.paused = p.boolean("paused", o.paused);
    o.line_color = p.string("line_color", o.line_color);
    o.accent_color = p.string("accent_color", o.accent_color);
    o.background_color = p.string("background_color", o.background_color);
    o.line_style = p.string("line_style", o.line_style);
    o.spacing = float(p.number("spacing", o.spacing));
    o.line_width = float(p.number("line_width", o.line_width));
    o.rotation = float(p.number("rotation", o.rotation));
    o.amplitude = float(p.number("amplitude", o.amplitude));
    o.scale = float(p.number("scale", o.scale));
    o.twist = float(p.number("twist", o.twist));
    o.speed = float(p.number("speed", o.speed));
    o.variation = float(p.number("variation", o.variation));
    o.mouse_interaction = p.boolean("mouse_interaction", o.mouse_interaction);
    o.mouse_radius = float(p.number("mouse_radius", o.mouse_radius));
    o.mouse_strength = float(p.number("mouse_strength", o.mouse_strength));
    o.bounce = float(p.number("bounce", o.bounce));
    o.return_duration = float(p.number("return_duration", o.return_duration));
    o.click_ripple = p.boolean("click_ripple", o.click_ripple);
    o.intro = p.boolean("intro", o.intro);
    o.fade = float(p.number("fade", o.fade));
    o.light_mode = float(p.number("light_mode", o.light_mode));
    return waves::build(o);
}
}
BAMBOO_COMPONENT_ENTRY(waves, build_waves)
