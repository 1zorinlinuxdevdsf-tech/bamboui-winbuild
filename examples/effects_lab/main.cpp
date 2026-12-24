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

// BamboUI · Effects Lab
//
// A deliberately heavy stress app: every component in the library, many
// simultaneous backdrop/post effects, moving content behind glass, and a
// rebuild loop that can be toggled from the UI. It exists to exercise the
// renderer, scheduling and caching paths under pressure.

#include <bamboo/bamboo.hpp>

#include <cstdlib>

#include "view.hpp"

using namespace bamboo;

WindowOptions bamboo_app_window() {
    WindowOptions options;
    options.title = "BamboUI · Effects Lab (stress)";
    options.vsync = true;
    if (const char* v = std::getenv("BAMBOO_VSYNC")) options.vsync = std::atoi(v) != 0;
    options.width = 1600;
    options.height = 1000;
    if (const char* w = std::getenv("BAMBOO_LAB_W")) options.width = std::atoi(w);
    if (const char* h = std::getenv("BAMBOO_LAB_H")) options.height = std::atoi(h);
    return options;
}

Theme bamboo_app_theme() {
    Theme t = Theme::dark();
    t.bg = rgb(0x06080E);
    t.surface = rgb(0x0E131D);
    t.surface_alt = rgb(0x151C2A);
    t.fg = rgb(0xEEF4FF);
    t.fg_muted = rgb(0x9AA8C2);
    t.border = rgb(0x2A3447);
    t.primary = rgb(0x8B7CFF);
    t.primary_fg = colors::white;
    t.danger = rgb(0xFF6B8A);
    t.success = rgb(0x4DE2A8);
    t.shadow_color = rgba(0x000000, 180);
    return t;
}

int main() {
    return App::run(bamboo_app_window(), bamboo_app_theme(), effects_lab::build);
}
