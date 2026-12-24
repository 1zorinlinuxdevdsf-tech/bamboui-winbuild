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
#include <bamboo/ui/style.hpp>
#include <bamboo/ui/text_run.hpp>
#include <string>
#include <vector>

namespace bamboo::txt {

// Style knobs owned by the text component. Resolved per node during layout.
struct TextProps {
    std::string value{};
    float size = 15.0f;
    FontWeight weight = FontWeight::Regular;
    // Precise numeric weight (CSS 1..1000); 0 = use weight.
    float weight_num = 0.0f;
    std::string font_family; // empty = default font
    float line_height = 1.35f;
    float letter_spacing = 0.0f;
    TextAlign align = TextAlign::Start;
    TextWrap wrap = TextWrap::Wrap;
    int line_clamp = 0;
    // Parsed inline markdown. Empty means "render value as one plain run".
    bool markdown = true;
    // Text selection and the I-beam. Labels that are chrome (tabs, buttons)
    // turn it off so a click never starts a text selection there.
    bool selectable = true;
    // > 0 lays the text out on a fixed character grid: every cluster occupies
    // 1 or 2 columns of this width, glyphs are positioned at column * width
    // instead of accumulating advances, and ligatures/kerning are off. This is
    // what lets a terminal reuse the normal text renderer (Style::cell_width
    // feeds it). 0 keeps the normal paragraph layout.
    float cell_width = 0.0f;
    std::vector<TextRun> runs{};
};

struct Metrics {
    float width = 0.0f;
    float height = 0.0f;
    int lines = 0;
};

} // namespace bamboo::txt
