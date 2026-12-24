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
// Port 1:1 de React Bits TiltedCard (https://reactbits.dev/components/tilted-card).
// Fuente: src/content/Components/TiltedCard/TiltedCard.jsx — MIT + Commons
// Clause License Condition v1.0, Copyright (c) 2026 David Haz.
#include <bamboo/ui/signal.hpp>
#include <string>

namespace bamboo::tiltedcard {

struct TiltedCardProps {
    // BamboUI pixel layout (React CSS defaults '100%'/'300px' mapped to px).
    float container_width = 300.0f;
    float container_height = 300.0f;
    float image_width = 300.0f;
    float image_height = 300.0f;

    // React Bits TiltedCard props (snake_case, same defaults).
    std::string caption_text = "";
    float scale_on_hover = 1.05f;
    float rotate_amplitude = 12.0f;
    bool show_tooltip = true;
    float radius = 15.0f;
    float perspective = 800.0f;
    float smoothness = 0.6f;
    float glare = 0.5f;
    std::string glare_color = "#ffffff";
    float shadow = 0.5f;
    float parallax = 1.0f;
    std::string axis = "both"; // both | horizontal | vertical
    bool reverse = false;
    bool floating = false;
    bool intro = true;
    float intro_delay = 0.0f;

    // BamboUI content/integration extensions.
    std::string title = "Tilted Card";
    std::string subtitle = "";
    float padding = 16.0f;
    float title_size = 15.0f;
    float subtitle_size = 11.0f;
    std::string surface = "";
    std::string title_color = "";
    std::string subtitle_color = "";
    std::string border_color = "";
    bool paused = false;
};

struct TiltedCardState {
    // Reactive outputs (bind_style consumes these without rebuilding).
    Signal<float> rotate_x{0.0f};
    Signal<float> rotate_y{0.0f};
    Signal<float> scale{1.0f};
    Signal<float> lift{0.0f};
    Signal<float> glare{0.0f};
    Signal<float> glare_x{50.0f};
    Signal<float> glare_y{50.0f};
    Signal<float> translate_y{0.0f};
    Signal<float> opacity{1.0f};
    Signal<float> press{0.0f};
    Signal<float> shadow_offset_x{0.0f};
    Signal<float> shadow_offset_y{12.0f};
    Signal<float> shadow_scale_x{0.86f};
    Signal<float> shadow_scale_y{0.86f};
    Signal<float> shadow_opacity{0.0f};
    Signal<float> caption_opacity{0.0f};
    Signal<float> caption_offset_x{0.0f};
    Signal<float> caption_offset_y{0.0f};
    Signal<float> caption_rotation{0.0f};

    // Pointer input (updated by hover callbacks).
    float pointer_nx = 0.0f, pointer_ny = 0.0f;
    float pointer_x = 0.0f, pointer_y = 0.0f;
    bool pointer_inside = false;
    bool pressed = false;
    bool press_moved = false;

    // Internal spring state.
    float vrx = 0.0f, vry = 0.0f, vlift = 0.0f, vty = 0.0f, vpress = 0.0f;
    float vflip = 0.0f, flip = 0.0f, vtip = 0.0f, tip = 0.0f;
    float vshown = 0.0f, shown = 0.0f;
    float cap_x = 0.0f, cap_y = 0.0f, pointer_vx = 0.0f;
    float time = 0.0f;
    float intro_elapsed = 0.0f;
    float opacity_value = 1.0f;
    bool intro_started = false;

    // React Bits pointer mapping: nx/ny from local coordinates (0..1 in box).
    void move(float x, float y, float width, float height);
    void enter() { pointer_inside = true; }
    void leave();
    void press_down() { pressed = true; press_moved = false; }
    void press_up() { pressed = false; }
    // Advances one frame using the exact spring integrator (240 Hz substeps).
    // Returns true while any spring/intro/caption motion is still active.
    bool step(double dt, const TiltedCardProps& props);
    [[nodiscard]] bool busy() const { return busy_; }

private:
    bool busy_ = false;
};

} // namespace bamboo::tiltedcard
