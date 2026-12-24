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
#include <bamboo/ui/color.hpp>
#include <bamboo/ui/paint.hpp>
#include <cstdint>

namespace bamboo {

enum class ScrollbarMode : uint8_t {
    Auto,    // visible only while the content overflows
    Always,  // visible even when the content fits
    Hover,   // visible only while the pointer is over the scrollbar
    Hidden,  // never visible, but wheel scrolling still works
    Inherit, // horizontal override: follow the vertical `mode`
};

enum class ScrollbarSide : uint8_t { Right, Left };

// Which axis a viewport scrolls on. Horizontal scrolling applies to column
// containers, where the cross axis is the width; the bar sits at the bottom.
enum class ScrollAxis : uint8_t { Vertical, Horizontal, Both };

// When the scrollbar becomes visible. `Inherit` uses the app default set with
// bamboo::scroll::set_reveal_on_container_hover_default().
enum class ScrollbarReveal : uint8_t {
    Inherit,
    Visible,
    OnContainerHover,
};

namespace scroll {

[[nodiscard]] bool reveal_on_container_hover_default();
void set_reveal_on_container_hover_default(bool enabled);

[[nodiscard]] inline bool resolve_reveal_on_container_hover(ScrollbarReveal reveal) {
    if (reveal == ScrollbarReveal::OnContainerHover) return true;
    if (reveal == ScrollbarReveal::Visible) return false;
    return reveal_on_container_hover_default();
}

} // namespace scroll

// Appearance of one scrollbar part (thumb or track). Every visual choice is
// data here; the renderer only paints what these fields describe, falling back
// to the Theme's scrollbar tokens when no fill/glass is configured.
//
// A part paints a flat `color`, a linear `gradient` (when enabled), a backdrop
// `liquid_glass` effect, or any combination (glass behind the fill). `opacity`
// multiplies the fill/gradient alpha. The `hover_*` fields override the
// resting part while the scrollbar is hovered; a negative `hover_opacity`
// inherits `opacity`.
struct ScrollbarStyle {
    Color color = colors::transparent;
    Gradient gradient{};
    float opacity = 1.0f;
    bool liquid_glass = false;
    LiquidGlass glass{};

    Color hover_color = colors::transparent;
    Gradient hover_gradient{};
    float hover_opacity = -1.0f;
    bool hover_liquid_glass = false;
    LiquidGlass hover_glass{};
};

// Low-level scroll behavior. Components expose this through friendly props;
// the core only uses these values during layout, hit-testing and painting.
struct ScrollOptions {
    bool enabled = false;
    ScrollbarMode mode = ScrollbarMode::Auto;
    // Optional override for the horizontal bar. Inherit uses `mode` for both
    // axes; input fields set it to Hidden so horizontal overflow follows the
    // caret without drawing a bar while the vertical bar stays visible.
    ScrollbarMode mode_x = ScrollbarMode::Inherit;
    ScrollbarSide side = ScrollbarSide::Right;
    ScrollAxis axis = ScrollAxis::Vertical;

    // Thin capsule by default. The hover width expands the bar without
    // changing the thumb position.
    float width = 4.0f;
    float hover_width = 8.0f;
    float inset = 2.0f;
    // Negative means "use the full capsule radius".
    float radius = -1.0f;
    float min_thumb = 20.0f;
    // Reserve a gutter for the bar so content never runs underneath it.
    // Set false only when an overlay scrollbar is intentional.
    bool reserve_space = true;

    // Consolas/logs: keep the viewport glued to the bottom as content grows.
    bool auto_bottom = false;

    // Fully customizable thumb/track paint. Geometry (width, hover_width,
    // radius, inset, min_thumb) lives above; these carry fill, opacity,
    // gradients, hover overrides and liquid glass.
    ScrollbarStyle thumb{};
    ScrollbarStyle track{};

    // Legacy flat colors: still accepted and used as a fallback when the new
    // thumb/track styles don't declare a fill. Transparent = Theme token.
    Color thumb_color = colors::transparent;
    Color track_color = colors::transparent;

    // Scrollbar reveal behavior. Inherit uses the app default.
    ScrollbarReveal reveal = ScrollbarReveal::Inherit;
};

// Mode that governs the horizontal scrollbar. By default it mirrors the
// vertical mode; a viewport can hide/dim the horizontal bar independently.
[[nodiscard]] inline ScrollbarMode horizontal_scrollbar_mode(
    const ScrollOptions& options) {
    return options.mode_x == ScrollbarMode::Inherit ? options.mode : options.mode_x;
}

} // namespace bamboo
