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
// Port 1:1 de React Bits Particles (https://reactbits.dev/backgrounds/particles).
// Fuente: src/content/Backgrounds/Particles/Particles.jsx — MIT + Commons
// Clause License Condition v1.0, Copyright (c) 2026 David Haz.
#include <string>
#include <string_view>

namespace bamboo::particles {

struct ParticlesProps {
    // BamboUI layout integration props.
    float width = 360.0f;
    float height = 168.0f;
    float radius = 0.0f;
    float opacity = 1.0f;
    float paint_hz = 30.0f;
    bool paused = false;

    // React Bits Particles props (same names/defaults, snake_case).
    float particle_count = 200.0f;
    float particle_spread = 10.0f;
    float speed = 0.1f;
    // React Bits takes an array; BamboUI stores it as a comma-separated list.
    std::string particle_colors = "#ffffff";
    bool move_particles_on_hover = true;
    float particle_hover_factor = 1.0f;
    bool alpha_particles = false;
    float particle_base_size = 100.0f;
    float size_randomness = 1.0f;
    float camera_distance = 20.0f;
    bool disable_rotation = false;
    std::string shape = "circle"; // circle | square | ring | sparkle
    float glow = 0.5f;
    float twinkle = 0.3f;
    float depth_of_field = 0.0f;
    bool connections = false;
    float connection_distance = 110.0f;
    std::string hover_effect = "parallax"; // parallax | repel | attract
    float hover_radius = 140.0f;
    bool click_burst = true;
    std::string drift = "none"; // none | up | down | forward
    float drift_speed = 1.0f;
    float variation = 0.0f;
    bool intro = true;
    float light_mode = 0.0f; // 0/1 numeric for uniformity with shader props
};

} // namespace bamboo::particles
