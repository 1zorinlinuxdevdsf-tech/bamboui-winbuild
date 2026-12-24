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
// Port 1:1 de React Bits ShinyText (https://reactbits.dev/text-animations/shiny-text).
// Fuente: src/content/TextAnimations/ShinyText/ShinyText.jsx — MIT + Commons
// Clause License Condition v1.0, Copyright (c) 2026 David Haz.
#include <string>
#include <string_view>

namespace bamboo::shinytext {

namespace contract {
inline constexpr std::string_view kComponentId = "shiny_text";
inline constexpr float kMinFontSize = 6.0f;
inline constexpr float kLeading = 1.15f;
inline constexpr float kFalloff[6] = {0.0f, 0.2f, 0.4f, 0.6f, 0.8f, 1.0f};
inline constexpr int kFalloffCount = 6;
inline constexpr float kMinSpeed = 0.1f;
inline constexpr float kMinShineWidth = 2.0f;
inline constexpr float kMaxShineWidth = 200.0f;
inline constexpr int kMaxBands = 3;
inline constexpr float kPi = 3.14159265358979323846f;
} // namespace contract

struct ShinyTextProps {
    std::string text = "Shiny Text";
    // Empty color strings resolve through Theme::current() tokens.
    std::string color = "#b5b5b5";
    std::string shine_color = "#ffffff";
    float speed = 2.0f;      // React Bits `speed` in seconds (full sweep)
    float delay = 0.0f;      // seconds between loops
    float angle = 120.0f;    // CSS degrees (120 default); converted to BamboUI axis
    float shine_width = 40.0f;
    float softness = 0.8f;
    int bands = 1;
    float glow = 0.0f;
    std::string direction = "left"; // left | right
    std::string easing = "smooth";  // linear | smooth | snappy
    std::string trigger = "loop";   // loop | hover | view
    bool yoyo = false;
    bool follow_pointer = false;
    bool pause_on_hover = false;
    bool disabled = false;
    // BamboUI presentation extensions.
    float size = 22.0f;
    bool bold = true;
    float paint_hz = 60.0f;
};

} // namespace bamboo::shinytext
