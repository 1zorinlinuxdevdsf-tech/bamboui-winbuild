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

#include "minimap_ui.hpp"

#include "../../logic/editor_state.hpp"
#include "../../logic/minimap/minimap_cache.hpp"
#include "../../logic/minimap/minimap_geometry.hpp"
#include "../../logic/minimap/minimap_palette.hpp"
#include "../viewport/viewport.hpp"

#include <bamboo/core/app.hpp>
#include <bamboo/core/frame.hpp>
#include <bamboo/ui/theme.hpp>

#include <algorithm>
#include <cmath>
#include <string>

namespace bamboo::code_editor::ui::minimap {

namespace {

using namespace logic;

constexpr float kMinimapMetricEpsilon = 1e-4f;
// Extra minimap rows kept rendered above/below the visible lane window.
// They let scrolling slide a bounded node pool without rebuilding the frame.
// The cache prefetches syntax spans further out (Innerta-style viewport
// neighborhood), so moving the pool window only builds the newly revealed
// rows and only re-queries when the built window leaves the prefetch span.
constexpr uint32_t kMinimapPoolOverscanLines = 24;
constexpr uint32_t kMinimapCachePrefetchLines = 192;
// Bound the number of painted segments in the single batched minimap node;
// past this cap the minimap behaves as a block-LOD overview instead of
// growing with pathological lines/options.
constexpr size_t kMinimapBatchMaxRects = 4096;

float editor_max_scroll_y(EditorState& state, const CodeEditorProps& props) {
    const float line_height = viewport::line_height_for(props.size);
    const float content_height =
        viewport::kTopPad +
        (float(state.buffer.line_count()) + viewport::kBottomPadLines) * line_height;
    return std::max(0.0f, content_height - state.editor_h);
}

std::string scroll_key(const CodeEditorProps& props) {
    return props.name + "::scroll";
}

void set_scroll_offset(Ui& ui, const CodeEditorProps& props, float y, float max_y) {
    const float clamped = std::clamp(y, 0.0f, std::max(0.0f, max_y));
    const std::string key = scroll_key(props);
    if (std::fabs(ui.scroll_offset(key) - clamped) <= kMinimapMetricEpsilon) return;
    // Hosts apply the offset to the live viewport in place (shifting rects
    // and firing on_scroll); no full tree rebuild is needed for minimap
    // clicks/drags/wheel.
    ui.set_scroll_offset(key, clamped);
}

float minimap_segment_height_for(const MinimapOptions& options) {
    return std::min(
        std::max(options.line_height, options.min_line_thickness),
        std::max(options.min_line_thickness,
                 options.line_height * std::clamp(options.line_fill, 0.0f, 1.0f)));
}

void visible_line_range(const logic::minimap::MinimapMetrics& metrics,
                        uint32_t total_lines, uint32_t& first, uint32_t& last) {
    const float scroll_top = std::max(0.0f, metrics.minimap_scroll_top);
    first = std::min(total_lines, uint32_t(std::floor(scroll_top)));
    last = std::min(
        total_lines,
        uint32_t(std::ceil(scroll_top + std::max(0.0f, metrics.visible_minimap_lines))));
    if (last < first) last = first;
}

void pool_window_for(uint32_t visible_first, uint32_t visible_last,
                     uint32_t total_lines, uint32_t& first, uint32_t& last) {
    first = visible_first > kMinimapPoolOverscanLines
                ? visible_first - kMinimapPoolOverscanLines
                : 0u;
    last = std::min(total_lines, visible_last + kMinimapPoolOverscanLines);
    if (last <= first && first < total_lines) last = first + 1;
}

// Rebuilds the batched minimap rect list for [pool_first, pool_last) from the
// compact per-line cache. All rects live in ONE Element node (local coords
// relative to pool_first), so scrolling only moves that node and the thumb
// and the renderer paints/hashes a compact vector instead of thousands of
// child nodes. No Element/node allocations happen here; the vector keeps its
// capacity across frames.
size_t build_batch_rects(Frame& frame, EditorState& state, const MinimapOptions& options,
                         uint32_t pool_first, uint32_t pool_last) {
    if (state.minimap_batch_node == kInvalidNode ||
        state.minimap_batch_node >= frame.node_count()) {
        return 0;
    }
    Node& batch = frame.node(state.minimap_batch_node);
    batch.paint_rects.clear();
    const float segment_height =
        state.minimap_segment_height > 0.0f
            ? state.minimap_segment_height
            : minimap_segment_height_for(options);
    const float segment_offset_y =
        (options.line_height - segment_height) * 0.5f;
    for (uint32_t line = pool_first; line < pool_last; ++line) {
        const logic::minimap::MinimapLine* data = state.minimap_cache.line(line);
        if (!data) continue;
        const float row_y =
            (float(line) - float(pool_first)) * options.line_height + segment_offset_y;
        for (const logic::minimap::MinimapSegment& segment : data->segments) {
            if (segment.w <= 0.0f) continue;
            if (batch.paint_rects.size() >= kMinimapBatchMaxRects) {
                return batch.paint_rects.size();
            }
            batch.paint_rects.push_back(RectPaint{
                Rect{options.padding + segment.x, row_y, segment.w, segment_height},
                segment.color});
        }
    }
    return batch.paint_rects.size();
}

void update_thumb_visual(EditorState& state) {
    if (!state.minimap_theme_valid || state.minimap_thumb_node == kInvalidNode) return;
    Frame& frame = detail::frame();
    if (state.minimap_thumb_node >= frame.node_count()) return;
    const logic::minimap::MinimapPalette palette =
        logic::minimap::resolve_minimap_palette(state.minimap_theme,
                                                state.effective_minimap_options);
    const Color fill = state.minimap_dragging
                           ? palette.viewport_active
                           : (state.minimap_hovering_thumb
                                  ? palette.viewport_hover
                                  : palette.viewport);
    frame.node(state.minimap_thumb_node).style.bg = fill;
}

bool hit_minimap(const EditorState& state, float local_x, float local_y,
                 float& minimap_x, float& minimap_y) {
    if (!state.minimap_active || !state.minimap_rect_valid) return false;
    const Rect& lane = state.minimap_rect;
    const float window_x = state.editor_x + local_x;
    const float window_y = state.editor_y + local_y;
    if (!lane.contains(window_x, window_y)) return false;
    minimap_x = window_x - lane.x;
    minimap_y = window_y - lane.y;
    return true;
}

bool minimap_interaction_enabled(const EditorState& state) {
    const MinimapOptions& options = state.effective_minimap_options;
    return options.enabled && options.interactive;
}

bool sync_metrics(Ui& ui, const CodeEditorProps& props, EditorState& state,
                  float& max_scroll_y, float& scroll_y,
                  logic::minimap::MinimapMetrics& metrics) {
    if (!state.minimap_rect_valid || state.minimap_rect.h <= 0.0f) return false;
    const MinimapOptions& options = state.effective_minimap_options;
    const float line_height = viewport::line_height_for(props.size);
    max_scroll_y = editor_max_scroll_y(state, props);
    scroll_y = std::max(0.0f, ui.scroll_offset(scroll_key(props)));
    const uint32_t total_lines =
        std::max(1u, state.buffer.line_count());
    metrics = logic::minimap::compute_minimap_metrics(
        options, state.minimap_rect.h, total_lines, state.editor_h, line_height,
        scroll_y, max_scroll_y);
    return true;
}

} // namespace

Element build(Ui& ui, const CodeEditorProps& props, EditorState& state,
              const Theme& theme, float editor_width, float editor_height) {
    const MinimapOptions& options = state.effective_minimap_options;
    const logic::minimap::MinimapSize size =
        logic::minimap::resolve_minimap_size(options, editor_width);
    if (!size.visible) {
        state.minimap_active = false;
        state.minimap_rect_valid = false;
        state.minimap_rect = Rect{};
        state.minimap_dragging = false;
        state.minimap_hovering_thumb = false;
        state.minimap_lane_node = kInvalidNode;
        state.minimap_batch_node = kInvalidNode;
        state.minimap_thumb_node = kInvalidNode;
        state.minimap_theme_valid = false;
        state.minimap_pool_used = 0;
        state.minimap_rendered_segments.clear();
        return Element{};
    }

    const logic::minimap::MinimapPalette palette =
        logic::minimap::resolve_minimap_palette(theme, options);
    const float lane_height = editor_height > 0.0f ? editor_height : ui.height();
    const float line_height = viewport::line_height_for(props.size);
    const float max_scroll_y = editor_max_scroll_y(state, props);
    const float scroll_y = std::max(0.0f, ui.scroll_offset(scroll_key(props)));
    const uint32_t total_lines = std::max(1u, state.buffer.line_count());

    const logic::minimap::MinimapMetrics metrics =
        logic::minimap::compute_minimap_metrics(
            options, lane_height, total_lines, editor_height, line_height, scroll_y,
            max_scroll_y);

    uint32_t first_line = 0;
    uint32_t last_line = 0;
    visible_line_range(metrics, total_lines, first_line, last_line);
    uint32_t build_first = 0;
    uint32_t build_last = 0;
    pool_window_for(first_line, last_line, total_lines, build_first, build_last);
    state.minimap_cache.ensure(state.buffer, state.syntax, theme, options,
                               size.content_width, build_first, build_last,
                               kMinimapCachePrefetchLines);

    Element lane = div().flex_col().shrink(0.0f).w(px(size.lane_width)).h(pct(100.0f))
                       .bg(palette.background)
                       .opacity(std::clamp(options.opacity, 0.0f, 1.0f))
                       .clip()
                       .cursor(Cursor::Arrow)
                       .key(props.name + "::minimap");
    lane.style().position = PositionMode::Relative;
    lane.ignore_drag();

    state.minimap_lane_node = lane.id();
    state.minimap_batch_node = kInvalidNode;
    state.minimap_thumb_node = kInvalidNode;
    state.minimap_lane_width = size.lane_width;
    state.minimap_line_height = options.line_height;
    state.minimap_content_width = size.content_width;
    state.minimap_segment_height = minimap_segment_height_for(options);
    state.minimap_theme = theme;
    state.minimap_theme_valid = true;
    state.minimap_built_first = build_first;
    state.minimap_built_last = build_last;
    state.minimap_rendered_segments.clear();
    state.minimap_pool_used = 0;

    lane.on_layout([&state, &ui](Rect rect) {
        const bool changed =
            !state.minimap_rect_valid ||
            std::fabs(state.minimap_rect.x - rect.x) > 0.01f ||
            std::fabs(state.minimap_rect.y - rect.y) > 0.01f ||
            std::fabs(state.minimap_rect.w - rect.w) > 0.01f ||
            std::fabs(state.minimap_rect.h - rect.h) > 0.01f;
        state.minimap_rect = rect;
        state.minimap_rect_valid = true;
        if (changed) ui.request_repaint();
    });

    lane.on_wheel([&state, &ui, props](float dx, float dy) {
        return wheel(ui, props, state, dx, dy);
    });

    const float batch_offset_y =
        -(metrics.minimap_scroll_top - float(build_first)) * options.line_height;
    const float batch_height =
        std::max(1u, build_last - build_first) * options.line_height;
    Element batch = div()
                        .absolute()
                        .left(0.0f)
                        .top(batch_offset_y)
                        .w(px(size.lane_width))
                        .h(px(batch_height))
                        .ignore_pointer();
    const NodeId batch_id = batch.id();
    lane.child(std::move(batch));
    state.minimap_batch_node = batch_id;
    {
        Frame& frame = detail::frame();
        Node& batch_node = frame.node(batch_id);
        batch_node.paint_rects.reserve(512);
        state.minimap_pool_used =
            build_batch_rects(frame, state, options, build_first, build_last);
    }
    state.minimap_rendered_segments.push_back(
        logic::MinimapRenderedSegment{batch_id, build_first, 0.0f});

    if (metrics.show_viewport) {
        const Color fill = state.minimap_dragging
                               ? palette.viewport_active
                               : (state.minimap_hovering_thumb
                                      ? palette.viewport_hover
                                      : palette.viewport);
        Element thumb = div()
                            .absolute()
                            .left(0.0f)
                            .top(metrics.viewport_y)
                            .w(px(size.lane_width))
                            .h(px(metrics.viewport_height))
                            .bg(fill)
                            .ignore_pointer();
        if (options.viewport_border_width > 0.0f &&
            palette.viewport_border.visible()) {
            thumb.border(options.viewport_border_width, palette.viewport_border);
        }
        state.minimap_thumb_node = thumb.id();
        lane.child(std::move(thumb));
    }

    state.minimap_active = true;
    return lane;
}

bool pointer_down(Ui& ui, const CodeEditorProps& props, EditorState& state,
                  float local_x, float local_y) {
    if (!minimap_interaction_enabled(state)) return false;
    float mm_x = 0.0f;
    float mm_y = 0.0f;
    if (!hit_minimap(state, local_x, local_y, mm_x, mm_y)) return false;
    (void)mm_x;

    float max_scroll_y = 0.0f;
    float scroll_y = 0.0f;
    logic::minimap::MinimapMetrics metrics;
    if (!sync_metrics(ui, props, state, max_scroll_y, scroll_y, metrics)) return false;

    if (!metrics.show_viewport) {
        // Short document: the lane still owns the press so it does not turn
        // into a caret placement at the far right of the editor.
        state.minimap_dragging = false;
        return true;
    }

    const MinimapOptions& options = state.effective_minimap_options;
    const bool inside_thumb =
        logic::minimap::minimap_point_in_viewport(metrics, mm_y);
    float progress = metrics.progress;
    if (!inside_thumb) {
        progress = logic::minimap::minimap_click_progress(metrics, options, mm_y);
        set_scroll_offset(ui, props, progress * max_scroll_y, max_scroll_y);
    }
    state.minimap_dragging = true;
    state.minimap_drag_last_y = mm_y;
    state.minimap_drag_progress = progress;
    state.minimap_hovering_thumb = inside_thumb;
    update_thumb_visual(state);
    return true;
}

bool pointer_move(Ui& ui, const CodeEditorProps& props, EditorState& state,
                  float local_x, float local_y) {
    if (!state.minimap_dragging) return false;
    if (!minimap_interaction_enabled(state) || !state.minimap_rect_valid) {
        state.minimap_dragging = false;
        return false;
    }
    (void)local_x;
    const float mm_y = state.editor_y + local_y - state.minimap_rect.y;
    const float delta_y = mm_y - state.minimap_drag_last_y;
    state.minimap_drag_last_y = mm_y;

    float max_scroll_y = 0.0f;
    float scroll_y = 0.0f;
    logic::minimap::MinimapMetrics metrics;
    if (!sync_metrics(ui, props, state, max_scroll_y, scroll_y, metrics)) {
        return true;
    }
    const float delta_progress = logic::minimap::minimap_drag_progress_delta(
        metrics, delta_y, state.minimap_rect.h);
    state.minimap_drag_progress =
        std::clamp(state.minimap_drag_progress + delta_progress, 0.0f, 1.0f);
    set_scroll_offset(ui, props, state.minimap_drag_progress * max_scroll_y,
                      max_scroll_y);
    return true;
}

bool pointer_up(Ui& ui, const CodeEditorProps& props, EditorState& state) {
    (void)props;
    (void)ui;
    if (!state.minimap_dragging) return false;
    state.minimap_dragging = false;
    state.minimap_hovering_thumb = false;
    update_thumb_visual(state);
    return true;
}

bool wheel(Ui& ui, const CodeEditorProps& props, EditorState& state, float dx,
           float dy) {
    (void)dx;
    if (!state.minimap_active || !minimap_interaction_enabled(state)) return false;
    if (dy == 0.0f) return false;
    const float line_height = viewport::line_height_for(props.size);
    const float max_scroll_y = editor_max_scroll_y(state, props);
    const float current = std::max(0.0f, ui.scroll_offset(scroll_key(props)));
    const float delta =
        -dy * line_height * state.effective_minimap_options.wheel_lines;
    set_scroll_offset(ui, props, current + delta, max_scroll_y);
    return true;
}

bool hover_move(Ui& ui, const CodeEditorProps& props, EditorState& state,
                float local_x, float local_y) {
    float mm_x = 0.0f;
    float mm_y = 0.0f;
    const bool inside = hit_minimap(state, local_x, local_y, mm_x, mm_y);
    bool hovering_thumb = false;
    if (inside && minimap_interaction_enabled(state) && !state.minimap_dragging) {
        float max_scroll_y = 0.0f;
        float scroll_y = 0.0f;
        logic::minimap::MinimapMetrics metrics;
        if (sync_metrics(ui, props, state, max_scroll_y, scroll_y, metrics)) {
            hovering_thumb =
                logic::minimap::minimap_point_in_viewport(metrics, mm_y);
        }
    }
    if (state.minimap_hovering_thumb != hovering_thumb) {
        state.minimap_hovering_thumb = hovering_thumb;
        update_thumb_visual(state);
    }
    return inside;
}

void hover_leave(Ui& ui, EditorState& state) {
    (void)ui;
    if (!state.minimap_hovering_thumb) return;
    state.minimap_hovering_thumb = false;
    update_thumb_visual(state);
}

void on_viewport_scroll(Ui& ui, const CodeEditorProps& props, EditorState& state,
                        float offset_y, float offset_x, float max_y, float max_x) {
    (void)offset_x;
    (void)max_x;
    if (!state.minimap_active || !state.minimap_rect_valid) return;
    const MinimapOptions& options = state.effective_minimap_options;
    if (!options.enabled) return;
    Frame& frame = detail::frame();
    if (state.minimap_lane_node >= frame.node_count()) return;
    const float lane_height = state.minimap_rect.h;
    if (lane_height <= 0.0f) return;
    const float line_height = viewport::line_height_for(props.size);
    const uint32_t total_lines = std::max(1u, state.buffer.line_count());
    const logic::minimap::MinimapMetrics metrics =
        logic::minimap::compute_minimap_metrics(
            options, lane_height, total_lines, state.editor_h, line_height,
            offset_y, max_y);
    const Rect lane_rect = state.minimap_rect;

    if (state.minimap_thumb_node != kInvalidNode &&
        state.minimap_thumb_node < frame.node_count() && metrics.show_viewport) {
        Node& thumb = frame.node(state.minimap_thumb_node);
        thumb.rect.y = lane_rect.y + metrics.viewport_y;
        thumb.style.top = metrics.viewport_y;
        if (std::fabs(thumb.rect.h - metrics.viewport_height) > 0.01f) {
            thumb.rect.h = metrics.viewport_height;
            thumb.style.height = px(metrics.viewport_height);
        }
    }

    uint32_t first_line = 0;
    uint32_t last_line = 0;
    visible_line_range(metrics, total_lines, first_line, last_line);
    if (first_line < state.minimap_built_first ||
        last_line > state.minimap_built_last) {
        uint32_t new_first = 0;
        uint32_t new_last = 0;
        pool_window_for(first_line, last_line, total_lines, new_first, new_last);
        if (state.minimap_theme_valid) {
            state.minimap_cache.ensure(
                state.buffer, state.syntax, state.minimap_theme, options,
                state.minimap_content_width, new_first, new_last,
                kMinimapCachePrefetchLines);
        }
        state.minimap_built_first = new_first;
        state.minimap_built_last = new_last;
        state.minimap_pool_used =
            build_batch_rects(frame, state, options, new_first, new_last);
        if (!state.minimap_rendered_segments.empty()) {
            state.minimap_rendered_segments.front().line = new_first;
        }
    }

    if (state.minimap_batch_node != kInvalidNode &&
        state.minimap_batch_node < frame.node_count()) {
        const float scroll_top = std::max(0.0f, metrics.minimap_scroll_top);
        const float local_y =
            -(scroll_top - float(state.minimap_built_first)) * options.line_height;
        const float batch_height =
            std::max(1u, state.minimap_built_last - state.minimap_built_first) *
            options.line_height;
        Node& batch = frame.node(state.minimap_batch_node);
        batch.rect.y = lane_rect.y + local_y;
        batch.rect.x = lane_rect.x;
        batch.rect.h = batch_height;
        batch.style.top = local_y;
        batch.style.left = 0.0f;
        batch.style.height = px(batch_height);
        if (!state.minimap_rendered_segments.empty()) {
            state.minimap_rendered_segments.front().node = state.minimap_batch_node;
        }
    }
    (void)ui;
}

} // namespace bamboo::code_editor::ui::minimap
