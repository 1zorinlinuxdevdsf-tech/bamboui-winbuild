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
#include <bamboo/components/particles/ParticlesApi.hpp>
namespace {
using namespace bamboo;
Element build_particles(Ui&, const Props& p) {
    particles::ParticlesProps o;
    o.width = float(p.number("width", o.width));
    o.height = float(p.number("height", o.height));
    o.radius = float(p.number("radius", o.radius));
    o.opacity = float(p.number("opacity", o.opacity));
    o.paint_hz = float(p.number("paint_hz", o.paint_hz));
    o.paused = p.boolean("paused", o.paused);
    o.particle_count = float(p.number("particle_count", o.particle_count));
    o.particle_spread = float(p.number("particle_spread", o.particle_spread));
    o.speed = float(p.number("speed", o.speed));
    o.particle_colors = p.string("particle_colors", o.particle_colors);
    o.move_particles_on_hover = p.boolean("move_particles_on_hover", o.move_particles_on_hover);
    o.particle_hover_factor = float(p.number("particle_hover_factor", o.particle_hover_factor));
    o.alpha_particles = p.boolean("alpha_particles", o.alpha_particles);
    o.particle_base_size = float(p.number("particle_base_size", o.particle_base_size));
    o.size_randomness = float(p.number("size_randomness", o.size_randomness));
    o.camera_distance = float(p.number("camera_distance", o.camera_distance));
    o.disable_rotation = p.boolean("disable_rotation", o.disable_rotation);
    o.shape = p.string("shape", o.shape);
    o.glow = float(p.number("glow", o.glow));
    o.twinkle = float(p.number("twinkle", o.twinkle));
    o.depth_of_field = float(p.number("depth_of_field", o.depth_of_field));
    o.connections = p.boolean("connections", o.connections);
    o.connection_distance = float(p.number("connection_distance", o.connection_distance));
    o.hover_effect = p.string("hover_effect", o.hover_effect);
    o.hover_radius = float(p.number("hover_radius", o.hover_radius));
    o.click_burst = p.boolean("click_burst", o.click_burst);
    o.drift = p.string("drift", o.drift);
    o.drift_speed = float(p.number("drift_speed", o.drift_speed));
    o.variation = float(p.number("variation", o.variation));
    o.intro = p.boolean("intro", o.intro);
    o.light_mode = float(p.number("light_mode", o.light_mode));
    return particles::build(o);
}
}
BAMBOO_COMPONENT_ENTRY(particles, build_particles)
