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
#include <bamboo/components/shiny_text/ShinyTextTypes.hpp>
#include <bamboo/ui/color.hpp>
#include <bamboo/ui/paint.hpp>
#include <array>

namespace bamboo::shinytext::logic {

struct StopSample {
    Color color{};
    float amount = 0.0f;
    float position = 0.0f;
    float order = 0.0f;
};

// Exact JS blend() in linear-light 2.2 space.
Color blend_color(Color from, Color to, float amount);

float extent(const ShinyTextProps& props);
float entry_position(const ShinyTextProps& props);
float exit_position(const ShinyTextProps& props);
float ease_sweep(const std::string& easing, float t);
float locate_pointer(float x, float y, float width, float height, float angle_css_deg);

// Returns the sweep position in percent units (can be outside 0..100), or
// nullopt when the trigger is idle/disabled (solid base gradient).
struct SweepState {
    bool active = true;
    double elapsed = 0.0;
    bool paused = false;
    // follow_pointer spring state (percent units)
    float pos = 0.0f;
    float vel = 0.0f;
    bool has_pos = false;
    bool inside = false;
    float target = 0.0f;
    bool returning = false;
    float return_from = 0.0f;
    float return_to = 0.0f;
    double return_elapsed = 0.0;
};
void reset(SweepState& state, const ShinyTextProps& props);
// Advances timers/springs for dt seconds; returns true if the element should
// keep ticking (loop, hover/view sweep in progress, follow spring settling).
bool advance(SweepState& state, const ShinyTextProps& props, double dt);
bool has_sweep(const SweepState& state, const ShinyTextProps& props);
float sweep_position(const SweepState& state, const ShinyTextProps& props);

// Builds the full falloff stop list (base endpoints + 12/24/36 blended stops,
// downsampled to the renderer's 16-stop extended text gradient when bands > 1).
TextGradientStops build_text_gradient(Color base, Color shine, float pos,
                                      const ShinyTextProps& props);
TextGradientStops build_solid_text_gradient(Color base);
Gradient solid_gradient(Color base, float angle_css_deg);
float bamboo_angle(const ShinyTextProps& props);

} // namespace bamboo::shinytext::logic
