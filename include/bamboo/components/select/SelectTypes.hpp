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
#include <bamboo/components/contextmenu/ContextMenuTypes.hpp>
#include <bamboo/components/shadow/ShadowProps.hpp>

#include <functional>
#include <string>

namespace bamboo::select {

// A button that deploys a context menu below itself. Options are ordinary menu
// rows, so every row is a button component and can carry an SVG anywhere.
struct SelectProps {
    // Identifies the open flag in Ui::state() (`name + ".open"`).
    std::string name{"select"};
    // Chosen option. Empty shows the placeholder.
    std::string value{};
    std::string placeholder{"Seleccionar"};

    float width = 200.0f;
    float height = 40.0f;
    // -1 asks the theme for radius_input; 0 keeps the trigger square.
    float radius = -1.0f;
    float border_width = 1.0f;
    std::string border_color{};
    std::string background{};
    std::string text_color{};
    std::string placeholder_color{};
    float text_size = 14.0f;
    std::string weight{"regular"};
    float padding_x = 12.0f;

    // Chevron at the trailing edge: a raw "<svg ...>" string or an icon-pack
    // name. Empty hides it.
    std::string chevron{};
    float chevron_size = 14.0f;
    std::string chevron_color{};
    float chevron_padding = 10.0f;

    // Gap between the trigger and the panel.
    float menu_offset = 6.0f;
    // Background of the option that matches `value`; empty leaves it alone.
    std::string selected_background{"surface_alt"};

    // Rows of the panel. on_change reports MenuItem::value, or the label when
    // that is empty.
    // The panel carries its own shadow (menu.shadow), so the trigger and the
    // list can have different elevations.
    menu::ContextMenuProps menu{};
    shadow::ShadowProps shadow{};

    std::function<void(std::string)> on_change{};
};

} // namespace bamboo::select
