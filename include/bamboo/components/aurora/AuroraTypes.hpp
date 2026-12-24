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
// Port 1:1 de React Bits Aurora (https://reactbits.dev/backgrounds/aurora).
// Fuente: src/content/Backgrounds/Aurora/Aurora.jsx — MIT + Commons Clause
// License Condition v1.0, Copyright (c) 2026 David Haz.
#include <array>
#include <string>
#include <string_view>

namespace bamboo::aurora {

// Contract names shared by registry adapter, logic and shader surface preset.
// Values/defaults/ranges live in components/aurora/data/component.json and
// shaders/surfaces/aurora.json.
namespace contract {
inline constexpr std::string_view kComponentId = "aurora";
inline constexpr std::string_view kSurfacePreset = "aurora";
inline constexpr std::string_view kWidth = "width";
inline constexpr std::string_view kHeight = "height";
inline constexpr std::string_view kRadius = "radius";
inline constexpr std::string_view kOpacity = "opacity";
inline constexpr std::string_view kStop1 = "color_stop_1";
inline constexpr std::string_view kStop2 = "color_stop_2";
inline constexpr std::string_view kStop3 = "color_stop_3";
inline constexpr std::string_view kStop4 = "color_stop_4";
inline constexpr std::string_view kStop5 = "color_stop_5";
inline constexpr std::string_view kStopCount = "stop_count";
inline constexpr std::string_view kAmplitude = "amplitude";
inline constexpr std::string_view kBlend = "blend";
inline constexpr std::string_view kSpeed = "speed";
inline constexpr std::string_view kWaveHeight = "wave_height";
inline constexpr std::string_view kScale = "scale";
inline constexpr std::string_view kGlow = "glow";
inline constexpr std::string_view kBrightness = "brightness";
inline constexpr std::string_view kLayers = "layers";
inline constexpr std::string_view kDirection = "direction";
inline constexpr std::string_view kMouseInteraction = "mouse_interaction";
inline constexpr std::string_view kIntro = "intro";
inline constexpr std::string_view kLightMode = "light_mode";
inline constexpr std::string_view kPaused = "paused";
inline constexpr std::string_view kPaintHz = "paint_hz";
// Legacy aliases from the previous approximation (documented mapping).
inline constexpr std::string_view kLegacyColorA = "color_a";
inline constexpr std::string_view kLegacyColorB = "color_b";
inline constexpr std::string_view kLegacyColorC = "color_c";
inline constexpr std::string_view kLegacyIntensity = "intensity";
} // namespace contract

struct AuroraProps {
    // BamboUI layout integration (extension).
    float width = 360.0f;
    float height = 200.0f;
    float radius = 0.0f;

    // React Bits Aurora props (real names in snake_case; colorStops maps to
    // color_stop_1..5 + stop_count, and React's `height` maps to wave_height).
    std::array<std::string, 5> color_stops{"#5227FF", "#7cff67", "#5227FF", "#7cff67", "#5227FF"};
    int stop_count = 3;
    float amplitude = 1.0f;
    float blend = 0.5f;
    float speed = 1.0f;
    float wave_height = 0.45f;
    float scale = 1.0f;
    float glow = 0.6f;
    float brightness = 1.0f;
    int layers = 1;
    std::string direction = "top"; // top | bottom
    bool mouse_interaction = true;
    bool intro = true;
    float opacity = 1.0f;
    bool light_mode = false;
    bool paused = false;
    float paint_hz = -1.0f;

    // Legacy aliases (empty/negative = unset): color_a/b/c → stops 1..3,
    // intensity → brightness.
    std::string color_a{};
    std::string color_b{};
    std::string color_c{};
    float intensity = -1.0f;
};

} // namespace bamboo::aurora
