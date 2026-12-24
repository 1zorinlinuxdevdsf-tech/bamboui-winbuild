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

#include <bamboo/components/code_editor/CodeEditorTypes.hpp>
#include <bamboo/ui/element.hpp>

#include <cstdint>
#include <string_view>
#include <utility>

namespace bamboo { class Ui; struct Theme; }

namespace bamboo::code_editor::logic { struct EditorState; }

namespace bamboo::code_editor::ui::viewport {

inline constexpr float kTopPad = 12.0f;
inline constexpr int kOverscanLines = 24;
// Blank space kept below the last line (scroll beyond the end). Editors let
// the caret sit on the final line with room underneath instead of pinning it
// to the bottom edge.
inline constexpr float kBottomPadLines = 8.0f;

struct Geometry {
    float line_height = 0.0f;
    float gutter_width = 0.0f;
    float pad_x = 8.0f;
};

float line_height_for(float font_size);
Geometry geometry_for(Ui& ui, const CodeEditorProps& props, logic::EditorState& state);

// Width of the first byte_col bytes of line in the editor font.
float measure_prefix(std::string_view line, uint32_t byte_col, float font_size,
                     std::string_view font_family = "");

// Builds the gutter column and the lines column for the current scroll
// window (virtualized: spacers keep full-document geometry).
std::pair<Element, Element> build_columns(Ui& ui, const CodeEditorProps& props,
                                          logic::EditorState& state, const Theme& theme);

} // namespace bamboo::code_editor::ui::viewport
