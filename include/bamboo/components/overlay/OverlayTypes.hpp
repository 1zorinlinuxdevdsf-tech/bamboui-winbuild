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
#include <bamboo/components/shadow/ShadowProps.hpp>
#include <bamboo/ui/style.hpp>

#include <string>

namespace bamboo::overlay {

// A scrim that paints above the page and lays its children out centred, which
// is the modal pattern: the overlay goes *behind* the panel. It is an ordinary
// Element, so `build(props).child(panel)` is already a whole modal, and the
// panel can be any container — including one with a higher `index` when it
// lives outside the scrim.
struct OverlayProps {
    // ── layer ───────────────────────────────────────────────────────────────
    // Paint layer of the whole overlay subtree. Layers paint in ascending
    // order and the top one answers the pointer first, so a scrim at 1000 sits
    // over the page and a panel at 1001 sits over the scrim.
    int index = kOverlayIndex;
    // The host usually decides this; the registry path can create an overlay
    // without drawing it.
    bool visible = true;

    // ── geometry ────────────────────────────────────────────────────────────
    // A zero width/height fills the parent box: the scrim stretches between
    // the given edges instead of asking for a size in pixels. `inset` shrinks
    // every edge (negative bleeds over a padded ancestor) and the offsets
    // slide the whole scrim without resizing it.
    float width = 0.0f;
    float height = 0.0f;
    float inset = 0.0f;
    float offset_x = 0.0f;
    float offset_y = 0.0f;

    // ── content layout ──────────────────────────────────────────────────────
    // Children of the scrim are the modal content; these centre it by default.
    float padding = 24.0f;
    float gap = 12.0f;
    std::string direction = "column"; // column | row
    std::string align = "center";      // start | center | end | stretch
    std::string justify = "center";    // start | center | end | space_between | space_around

    // ── paint ───────────────────────────────────────────────────────────────
    std::string background = "#000000";
    // Alpha of the scrim, multiplied into the background's own alpha. It is not
    // Style::opacity: that one cascades, and the panel inside the scrim must
    // stay fully opaque.
    float opacity = 0.45f;
    // Second stop for a gradient scrim; empty keeps the flat background.
    std::string gradient_to{};
    float gradient_angle = 90.0f;

    bool border = false;
    float border_width = 1.0f;
    std::string border_color{};
    float radius = 0.0f;
    // -1 keeps the uniform radius for that corner.
    float radius_tl = -1.0f;
    float radius_tr = -1.0f;
    float radius_br = -1.0f;
    float radius_bl = -1.0f;
    bool clip = false;
    shadow::ShadowProps shadow{};

    // ── state ───────────────────────────────────────────────────────────────
    // Optional key for the open/close helpers in OverlayApi.hpp.
    std::string state_key{};
};

} // namespace bamboo::overlay
