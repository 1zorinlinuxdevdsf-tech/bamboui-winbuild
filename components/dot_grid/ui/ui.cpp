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
#include <bamboo/components/dot_grid/DotGridApi.hpp>
namespace {
using namespace bamboo;
Element build_dot_grid(Ui&, const Props& p) {
    dotgrid::DotGridProps o;
    o.width = float(p.number("width", o.width));
    o.height = float(p.number("height", o.height));
    o.radius = float(p.number("radius", o.radius));
    o.opacity = float(p.number("opacity", o.opacity));
    o.paint_hz = float(p.number("paint_hz", o.paint_hz));
    o.paused = p.boolean("paused", o.paused);
    o.dot_size = float(p.number("dot_size", o.dot_size));
    o.gap = float(p.number("gap", o.gap));
    o.base_color = p.string("base_color", o.base_color);
    o.active_color = p.string("active_color", o.active_color);
    o.proximity = float(p.number("proximity", o.proximity));
    o.strength = float(p.number("strength", o.strength));
    o.bounce = float(p.number("bounce", o.bounce));
    o.tension = float(p.number("tension", o.tension));
    o.return_duration = float(p.number("return_duration", o.return_duration));
    o.shock_radius = float(p.number("shock_radius", o.shock_radius));
    o.shock_strength = float(p.number("shock_strength", o.shock_strength));
    o.swell = float(p.number("swell", o.swell));
    o.stretch = float(p.number("stretch", o.stretch));
    o.glow = float(p.number("glow", o.glow));
    o.shape = p.string("shape", o.shape);
    o.fade = float(p.number("fade", o.fade));
    o.intro = p.boolean("intro", o.intro);
    o.mouse_interaction = p.boolean("mouse_interaction", o.mouse_interaction);
    o.click_shock = p.boolean("click_shock", o.click_shock);
    return dotgrid::build(o);
}
}
BAMBOO_COMPONENT_ENTRY(dot_grid, build_dot_grid)
