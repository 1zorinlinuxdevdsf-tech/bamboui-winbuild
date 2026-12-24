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
// Port 1:1 de React Bits SpotlightCard (https://reactbits.dev/components/spotlight-card).
// Fuente: src/content/Components/SpotlightCard/SpotlightCard.jsx — MIT + Commons
// Clause License Condition v1.0, Copyright (c) 2026 David Haz.
#include <bamboo/ui/signal.hpp>
#include <string>

namespace bamboo::spotlightcard {

struct SpotlightCardProps {
    // BamboUI layout extensions (React CSS defaults radius 1.5rem/padding 2rem
    // are represented as 24/32 px).
    float width = 280.0f;
    float height = 170.0f;
    float radius = 24.0f;
    float padding = 32.0f;

    // React Bits SpotlightCard props.
    std::string spotlight_color = ""; // empty -> palette.light
    float intensity = 0.15f;
    float spotlight_size = 240.0f;
    float softness = 0.7f;
    std::string shape = "circle"; // circle | beam
    float border_glow = 0.6f;
    float proximity = 80.0f;
    float smoothing = 0.3f;
    bool ambient = false;
    bool flare = true;
    float grain = 0.0f;
    std::string theme = "dark"; // dark | light

    // BamboUI content overrides/extensions.
    std::string title = "Spotlight Card";
    std::string subtitle = "Hover to move the light";
    std::string title_color = "";
    std::string subtitle_color = "";
    std::string surface = "";
    std::string border_color = "";
    float title_size = 15.0f;
    float subtitle_size = 11.0f;
    bool paused = false;
};

struct SpotlightCardState {
    // Reactive outputs consumed by bind_style.
    Signal<float> px{0.0f};
    Signal<float> py{0.0f};
    Signal<float> presence{0.0f};
    Signal<float> flare{0.0f};
    Signal<double> tick{0.0};

    // Current smoothed spotlight position/presence/flare.
    float x = 0.0f, y = 0.0f;
    float presence_value = 0.0f;
    float flare_value = 0.0f;
    float time = 0.0f;
    float width = 1.0f, height = 1.0f;
    float target_x = 0.0f, target_y = 0.0f;
    float presence_target = 0.0f;
    bool pointer_active = false;
    bool pressed = false;
    bool initialized = false;

    void set_target(float local_x, float local_y, float w, float h, float proximity,
                    bool pointer_in_window);
    void move(float x, float y, float width, float height) {
        set_target(x, y, width, height, 0.0f, true);
    }
    void enter() { pointer_active = true; }
    void leave() { pointer_active = false; presence_target = 0.0f; }
    void press_down() { pressed = true; }
    void press_up() { pressed = false; }
    void pulse_flare() { flare_value = 1.0f; }
    // Advances the exact smoothing/presence/flare formulas; returns busy.
    bool step(double dt, const SpotlightCardProps& props);
};

} // namespace bamboo::spotlightcard
