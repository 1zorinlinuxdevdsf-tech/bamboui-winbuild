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
// Port 1:1 de React Bits Waves (https://reactbits.dev/backgrounds/waves).
// Fuente: src/content/Backgrounds/Waves/Waves.jsx — MIT + Commons Clause
// License Condition v1.0, Copyright (c) 2026 David Haz.
#include <string>

namespace bamboo::waves {

struct WavesProps {
    // BamboUI layout integration props.
    float width = 360.0f;
    float height = 168.0f;
    float radius = 0.0f;
    float opacity = 1.0f;
    float paint_hz = 30.0f;
    bool paused = false;

    // React Bits Waves props (same names/defaults, snake_case).
    std::string line_color = "#ffffff";
    std::string accent_color = "";
    std::string background_color = "transparent";
    std::string line_style = "solid"; // solid | dashed
    float spacing = 10.0f;
    float line_width = 1.0f;
    float rotation = 0.0f;
    float amplitude = 32.0f;
    float scale = 1.0f;
    float twist = 1.0f;
    float speed = 1.0f;
    float variation = 0.0f;
    bool mouse_interaction = true;
    float mouse_radius = 175.0f;
    float mouse_strength = 1.0f;
    float bounce = 0.5f;
    float return_duration = 1.4f;
    bool click_ripple = true;
    bool intro = true;
    float fade = 0.0f;
    float light_mode = 0.0f;
};

} // namespace bamboo::waves
