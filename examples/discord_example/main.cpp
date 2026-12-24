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

// Discord example · app entry
//
// Window, theme and view selection only. The UI itself lives in view.cpp and
// in one file per column.

#include <bamboo/bamboo.hpp>

#include "ui.hpp"

using namespace bamboo;

WindowOptions bamboo_app_window() {
    WindowOptions options;
    options.title = "Discord · BamboUI";
    options.width = 1280;
    options.height = 800;
    return options;
}

Theme bamboo_app_theme() {
    // Discord's dark palette, applied through the same tokens every component
    // reads. The panels use these values directly, so a theme change here is
    // reflected without touching the layout.
    Theme theme = Theme::dark();
    theme.bg = discord_example::dc::kChat;
    theme.surface = discord_example::dc::kPanel;
    theme.surface_alt = discord_example::dc::kRail;
    theme.fg = discord_example::dc::kText;
    theme.fg_muted = discord_example::dc::kMuted;
    theme.border = discord_example::dc::kBorder;
    theme.primary = discord_example::dc::kBlurple;
    theme.primary_fg = colors::white;
    theme.danger = discord_example::dc::kRed;
    theme.success = discord_example::dc::kGreen;
    theme.shadow_color = rgba(0x000000, 120);
    return theme;
}

int main() {
    return App::run(bamboo_app_window(), bamboo_app_theme(),
                    discord_example::build_discord);
}
