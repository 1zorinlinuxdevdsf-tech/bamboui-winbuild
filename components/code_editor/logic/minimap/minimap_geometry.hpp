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

#include <cstdint>

namespace bamboo::code_editor::logic::minimap {

struct MinimapSize {
    bool visible = false;
    float lane_width = 0.0f;
    float content_width = 0.0f;
};

// Resolves the right-hand lane size. Mirrors Zed's `get_minimap_width`:
// width = min(editor_width * 15%, 80 columns * column_width), hidden when
// narrower than 20 columns; an explicit positive options.width wins.
MinimapSize resolve_minimap_size(const MinimapOptions& options, float editor_width);

// Scroll sync state for one frame. The minimap shows a constant-scale window
// of the document (not a compressed overview). `minimap_scroll_top` is in
// document lines; the viewport thumb is painted at `viewport_y` in the lane.
struct MinimapMetrics {
    float progress = 0.0f;
    float total_lines = 0.0f;
    float visible_editor_lines = 0.0f;
    float visible_minimap_lines = 0.0f;
    float minimap_scroll_top = 0.0f;
    bool show_viewport = false;
    float viewport_y = 0.0f;
    float viewport_height = 0.0f;
};

MinimapMetrics compute_minimap_metrics(const MinimapOptions& options,
                                       float minimap_height,
                                       uint32_t document_lines,
                                       float editor_viewport_height,
                                       float editor_line_height,
                                       float scroll_y,
                                       float max_scroll_y);

// Clicking outside the thumb centers the viewport on the clicked minimap
// line (Zed: top_position = click_y - thumb_height / 2). Returns the scroll
// progress in [0, 1].
float minimap_click_progress(const MinimapMetrics& metrics,
                             const MinimapOptions& options, float local_y);

// Pointer movement -> scroll progress delta while dragging. Zed's thumb moves
// one pixel per pointer pixel across its travel range.
float minimap_drag_progress_delta(const MinimapMetrics& metrics, float delta_y,
                                  float minimap_height);

bool minimap_point_in_viewport(const MinimapMetrics& metrics, float local_y);

} // namespace bamboo::code_editor::logic::minimap
