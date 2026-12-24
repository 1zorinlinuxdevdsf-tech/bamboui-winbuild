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

#include <functional>
#include <string>
#include <vector>

namespace bamboo::menu {

// One row of a menu. Chrome fields inherit from the menu when they keep their
// sentinel: negative widths/radii and empty color strings.
struct MenuItem {
    std::string label;
    // Identifies the option in selection menus. Empty falls back to `label`.
    std::string value;

    // Content drawn inside the row's button: a raw "<svg ...>" string or an
    // icon-pack name. Empty means a text-only row.
    std::string icon;
    // start (default), end, top or bottom. The icon keeps its own size and can
    // be nudged on both axes.
    std::string icon_position{"start"};
    float icon_size = 0.0f; // 0 -> the menu's item_icon_size
    float icon_offset_x = 0.0f;
    float icon_offset_y = 0.0f;
    std::string icon_color; // empty -> the row's text color

    // Keyboard hint drawn at the end of the row ("Ctrl+O", "F2").
    std::string shortcut;
    // A hairline instead of a row, for grouping options. Other fields are ignored.
    bool separator = false;
    // Paints the label and the icon with the theme's danger color.
    bool danger = false;

    bool enabled = true;

    // Per-row overrides of the internal button.
    float radius = -1.0f;
    float border_width = -1.0f;
    std::string border_color;
    std::string background;
    std::string hover_background;
    std::string text_color;

    std::function<void()> on_select{};
};

// One row with the menu defaults already applied.
struct ResolvedItem {
    std::string label;
    std::string value;
    std::string icon;
    std::string icon_position;
    float icon_size = 0.0f;
    float icon_offset_x = 0.0f;
    float icon_offset_y = 0.0f;
    std::string icon_color;
    std::string shortcut;
    bool separator = false;
    bool danger = false;
    bool enabled = true;
    float radius = 0.0f;
    float border_width = 0.0f;
    std::string border_color;
    std::string background;
    std::string hover_background;
    std::string text_color;
    std::function<void()> on_select{};
};

// The panel. Colors are strings so the manifest stays renderer-agnostic; empty
// means "use the theme".
struct ContextMenuProps {
    std::vector<MenuItem> items;

    // Panel box. 0 means "shrink to min_width"; the effective width is never
    // smaller than min_width.
    float width = 0.0f;
    float min_width = 180.0f;
    float padding = 4.0f;
    float gap = 2.0f;

    std::string background{}; // empty -> theme.surface
    bool border = true;
    float border_width = 1.0f;
    std::string border_color{}; // empty -> theme.border
    // Uniform radius; -1 asks the theme for radius_md. Every corner can be
    // overridden, and -1 there means "use radius".
    float radius = -1.0f;
    float radius_tl = -1.0f;
    float radius_tr = -1.0f;
    float radius_br = -1.0f;
    float radius_bl = -1.0f;

    // Defaults of the internal button that draws each row.
    float item_height = 32.0f;
    float item_padding = 10.0f;
    float item_radius = 6.0f;
    bool item_border = false;
    float item_border_width = 1.0f;
    std::string item_border_color{};     // empty -> theme.border
    std::string item_background{};       // empty -> transparent
    std::string item_hover_background{}; // empty -> theme.surface_alt
    std::string item_text_color{};       // empty -> theme.fg
    float item_text_size = 14.0f;
    std::string item_weight{"regular"};
    float item_icon_size = 14.0f;
    float item_icon_gap = 8.0f;    // space between the icon and the label
    std::string item_icon_color{}; // empty -> the row's text color
    float item_shortcut_size = 11.0f;
    std::string item_shortcut_color{}; // empty -> theme.fg_muted

    // Grouping hairlines (`MenuItem::separator`).
    float separator_height = 9.0f;
    std::string separator_color{}; // empty -> theme.border

    // The panel's own shadow. It follows the panel box and radii, so it matches
    // the outline even with per-corner radii.
    shadow::ShadowProps shadow{};
};

} // namespace bamboo::menu
