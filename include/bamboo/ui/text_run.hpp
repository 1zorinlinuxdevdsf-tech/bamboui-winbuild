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
#include <bamboo/ui/style.hpp>
#include <string>

namespace bamboo {

// One styled slice of a text node. The core carries runs, but it does not
// parse anything: components decide how a string becomes runs.
struct TextRun {
    std::string text{};
    FontWeight weight = FontWeight::Regular;
    // Precise numeric weight (CSS 1..1000); 0 = use weight.
    float weight_num = 0.0f;
    bool italic = false;
    bool underline = false;
    bool strikethrough = false;
    bool code = false;
    bool link = false;
    bool image = false;
    // A rounded background behind the run (Discord's mention and channel
    // chips). Additive: runs without it paint exactly as before.
    bool chip = false;
    Color chip_color = colors::transparent;
    // Solid rectangular fill behind the whole run. Unlike chip it has square
    // corners by default (background_radius = 0) and covers the full line
    // height; terminals paint one background per contiguous style run.
    Color background = colors::transparent;
    float background_radius = 0.0f;
    Color color = colors::transparent;
    std::string href{};
    // Font family for this run alone ("monospace" for inline code). Empty
    // uses the node's family.
    std::string font_family{};
};

} // namespace bamboo
