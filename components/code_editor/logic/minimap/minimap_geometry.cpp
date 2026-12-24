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

#include "minimap_geometry.hpp"

#include <algorithm>

namespace bamboo::code_editor::logic::minimap {

namespace {

constexpr float kMinGeometry = 0.01f;

float effective_line_height(const MinimapOptions& options) {
    return std::max(options.line_height, kMinGeometry);
}

float effective_column_width(const MinimapOptions& options) {
    return std::max(options.column_width, kMinGeometry);
}

} // namespace

MinimapSize resolve_minimap_size(const MinimapOptions& options, float editor_width) {
    MinimapSize size;
    if (!options.enabled) return size;

    const float padding = std::max(0.0f, options.padding);
    const float column_width = effective_column_width(options);
    if (options.width > 0.0f) {
        size.lane_width = std::max(options.width, padding * 2.0f + column_width);
        size.content_width = std::max(column_width, size.lane_width - padding * 2.0f);
        size.visible = true;
        return size;
    }
    if (!(editor_width > 0.0f)) return size;

    const float fraction = std::max(0.0f, options.width_fraction);
    const float max_content =
        std::max(0.0f, options.max_width_columns) * column_width;
    const float content = std::min(editor_width * fraction, max_content);
    const float min_content =
        std::max(0.0f, options.min_width_columns) * column_width;
    if (content <= 0.0f || content < min_content) return size;

    size.content_width = content;
    size.lane_width = content + padding * 2.0f;
    size.visible = true;
    return size;
}

MinimapMetrics compute_minimap_metrics(const MinimapOptions& options,
                                       float minimap_height,
                                       uint32_t document_lines,
                                       float editor_viewport_height,
                                       float editor_line_height,
                                       float scroll_y,
                                       float max_scroll_y) {
    MinimapMetrics metrics;
    const float lane_height = std::max(0.0f, minimap_height);
    const float mm_line_height = effective_line_height(options);
    const float ed_line_height = std::max(editor_line_height, kMinGeometry);

    metrics.total_lines = float(std::max(1u, document_lines));
    metrics.visible_editor_lines = std::max(0.0f, editor_viewport_height) / ed_line_height;
    metrics.visible_minimap_lines = lane_height / mm_line_height;
    metrics.progress =
        max_scroll_y > kMinGeometry
            ? std::clamp(scroll_y / max_scroll_y, 0.0f, 1.0f)
            : 0.0f;

    // Zed MinimapLayout::calculate_minimap_top_offset: as the editor scrolls,
    // the minimap window itself scrolls so its content scale stays constant.
    const float scrollable_minimap_lines =
        std::max(0.0f, metrics.total_lines - metrics.visible_minimap_lines);
    metrics.minimap_scroll_top = metrics.progress * scrollable_minimap_lines;

    const float scrollable_editor_lines =
        metrics.total_lines - metrics.visible_editor_lines;
    const bool content_larger_than_viewport = scrollable_editor_lines > kMinGeometry;
    if (options.show_viewport && content_larger_than_viewport && lane_height > 0.0f &&
        metrics.visible_editor_lines > 0.0f) {
        const float min_height =
            std::clamp(options.viewport_min_height, 0.0f, lane_height);
        const float raw_height =
            (metrics.visible_editor_lines / metrics.total_lines) * lane_height;
        metrics.viewport_height =
            std::clamp(raw_height, min_height, lane_height);
        metrics.viewport_y =
            metrics.progress * std::max(0.0f, lane_height - metrics.viewport_height);
        metrics.show_viewport = true;
    }
    return metrics;
}

float minimap_click_progress(const MinimapMetrics& metrics,
                             const MinimapOptions& options, float local_y) {
    const float line_height = effective_line_height(options);
    const float thumb_height =
        metrics.show_viewport ? metrics.viewport_height : 0.0f;
    const float top_position = std::max(0.0f, local_y - thumb_height * 0.5f);
    const float target_line =
        metrics.minimap_scroll_top + top_position / line_height;
    const float scrollable_lines =
        std::max(metrics.total_lines - metrics.visible_editor_lines, kMinGeometry);
    return std::clamp(target_line / scrollable_lines, 0.0f, 1.0f);
}

float minimap_drag_progress_delta(const MinimapMetrics& metrics, float delta_y,
                                  float minimap_height) {
    if (!metrics.show_viewport) return 0.0f;
    const float travel =
        std::max(0.0f, minimap_height - metrics.viewport_height);
    if (travel <= kMinGeometry) return 0.0f;
    return delta_y / travel;
}

bool minimap_point_in_viewport(const MinimapMetrics& metrics, float local_y) {
    if (!metrics.show_viewport) return false;
    return local_y >= metrics.viewport_y &&
           local_y <= metrics.viewport_y + metrics.viewport_height;
}

} // namespace bamboo::code_editor::logic::minimap
