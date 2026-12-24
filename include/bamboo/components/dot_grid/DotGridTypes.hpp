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
// Port 1:1 de React Bits DotGrid (https://reactbits.dev/backgrounds/dotgrid).
// Fuente: src/content/Backgrounds/DotGrid/DotGrid.jsx — MIT + Commons Clause
// License Condition v1.0, Copyright (c) 2026 David Haz.
#include <string>
#include <string_view>

namespace bamboo::dotgrid {

namespace contract {
inline constexpr std::string_view kComponentId = "dot_grid";
inline constexpr std::string_view kDefaultWidth = "width";
} // namespace contract

struct DotGridProps {
    // BamboUI layout integration props (box size/radius/cadence).
    float width = 360.0f;
    float height = 168.0f;
    float radius = 0.0f;
    float opacity = 1.0f;
    float paint_hz = 60.0f;
    bool paused = false;

    // React Bits DotGrid props (same names/defaults in snake_case).
    float dot_size = 5.0f;
    float gap = 18.0f;
    std::string base_color = "#3a3446";
    std::string active_color = "#ffffff";
    float proximity = 140.0f;
    float strength = 1.0f;
    float bounce = 0.6f;
    float tension = 0.4f;
    float return_duration = 0.8f;
    float shock_radius = 320.0f;
    float shock_strength = 5.0f;
    float swell = 0.8f;
    float stretch = 0.5f;
    float glow = 0.5f;
    std::string shape = "circle"; // circle | square
    float fade = 0.0f;
    bool intro = true;
    bool mouse_interaction = true;
    bool click_shock = true;
};

} // namespace bamboo::dotgrid
