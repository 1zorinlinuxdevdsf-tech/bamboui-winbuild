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

#include <bamboo/bamboo.hpp>

#include "view.hpp"

using namespace bamboo;

WindowOptions bamboo_app_window() {
    WindowOptions options;
    options.title = "BamboUI · border resize";
    options.width = 800;
    options.height = 500;
    return options;
}

Theme bamboo_app_theme() {
    Theme t = Theme::dark();
    t.bg = rgb(0x1E1E1E);
    t.surface = rgb(0x2A2A2A);
    t.surface_alt = rgb(0x333333);
    t.fg = rgb(0xEAEAEA);
    t.fg_muted = rgb(0x9E9E9E);
    t.border = rgb(0x555555);
    return t;
}

int main() {
    return App::run(bamboo_app_window(), bamboo_app_theme(), bamboo_app_view);
}