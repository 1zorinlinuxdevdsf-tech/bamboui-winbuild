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

#include "native_internal.hpp"

#include <bamboo/canvas/Canvas2D.hpp>
#include <bamboo/ui/color.hpp>

#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

namespace bamboo::native::detail {

namespace {

int clamp_byte(float value) {
    if (!std::isfinite(value)) return 0;
    return int(std::clamp(value, 0.0f, 1.0f) * 255.0f + 0.5f);
}

Color to_color(const bamboo_native_color& c) {
    return Color{uint8_t(clamp_byte(c.r)), uint8_t(clamp_byte(c.g)),
                 uint8_t(clamp_byte(c.b)), uint8_t(clamp_byte(c.a))};
}

bool fail(std::string* error, const std::string& message) {
    if (error) *error = message;
    return false;
}

} // namespace

bool convert_primitives_to_canvas(const bamboo_native_primitive* primitives,
                                  uint32_t count, canvas::Canvas2D& canvas,
                                  std::string* error) {
    if (count > BAMBOO_NATIVE_MAX_PRIMITIVES) {
        return fail(error, "primitives: count exceeds BAMBOO_NATIVE_MAX_PRIMITIVES");
    }
    if (count > 0 && !primitives) {
        return fail(error, "primitives: null primitive array");
    }
    canvas.clear();
    for (uint32_t i = 0; i < count; ++i) {
        const bamboo_native_primitive& p = primitives[i];
        if (p.struct_size != 0 && p.struct_size < sizeof(bamboo_native_primitive)) {
            return fail(error, "primitives: struct_size smaller than ABI requires at index " +
                                   std::to_string(i));
        }
        canvas.reset_state();
        canvas.reset_transform();
        const float opacity = std::isfinite(p.opacity)
                                  ? std::clamp(p.opacity, 0.0f, 1.0f)
                                  : 1.0f;
        canvas.set_global_alpha(opacity);
        if (p.has_clip) {
            canvas.set_clip_rect(p.clip_x, p.clip_y, p.clip_w, p.clip_h);
        }
        canvas.set_fill(to_color(p.fill));
        canvas.set_stroke(to_color(p.stroke));
        const float stroke_width = std::isfinite(p.stroke_width) && p.stroke_width > 0.0f
                                       ? p.stroke_width
                                       : 1.0f;
        canvas.set_line_width(stroke_width);

        switch (p.kind) {
            case BAMBOO_NATIVE_PRIMITIVE_RECT:
                if (p.has_fill) canvas.fill_rect(p.x, p.y, p.w, p.h);
                if (p.has_stroke) canvas.stroke_rect(p.x, p.y, p.w, p.h, 0.0f);
                break;
            case BAMBOO_NATIVE_PRIMITIVE_ROUND_RECT: {
                const float r = std::isfinite(p.radius) ? std::max(0.0f, p.radius) : 0.0f;
                if (p.has_fill) {
                    if (r > 0.0f) canvas.fill_round_rect(p.x, p.y, p.w, p.h, r);
                    else canvas.fill_rect(p.x, p.y, p.w, p.h);
                }
                if (p.has_stroke) canvas.stroke_rect(p.x, p.y, p.w, p.h, r);
                break;
            }
            case BAMBOO_NATIVE_PRIMITIVE_ELLIPSE:
                if (p.has_fill) canvas.fill_ellipse(p.cx, p.cy, p.rx, p.ry);
                if (p.has_stroke) canvas.stroke_ellipse(p.cx, p.cy, p.rx, p.ry);
                break;
            case BAMBOO_NATIVE_PRIMITIVE_LINE:
                if (p.has_stroke || p.has_fill) {
                    if (!p.has_stroke) canvas.set_stroke(to_color(p.fill));
                    canvas.draw_line(p.x0, p.y0, p.x1, p.y1);
                }
                break;
            case BAMBOO_NATIVE_PRIMITIVE_POLYGON:
            case BAMBOO_NATIVE_PRIMITIVE_POLYLINE: {
                if (p.point_count > BAMBOO_NATIVE_MAX_POINTS_PER_PRIMITIVE) {
                    return fail(error, "primitives: point_count exceeds limit at index " +
                                           std::to_string(i));
                }
                if (p.point_count == 0) break;
                if (!p.points) {
                    return fail(error, "primitives: null points at index " +
                                           std::to_string(i));
                }
                std::vector<canvas::CanvasPoint> pts;
                pts.reserve(p.point_count);
                for (uint32_t k = 0; k < p.point_count; ++k) {
                    const bamboo_native_point& pt = p.points[k];
                    if (!std::isfinite(pt.x) || !std::isfinite(pt.y)) {
                        return fail(error, "primitives: non-finite point at index " +
                                               std::to_string(i));
                    }
                    pts.push_back({pt.x, pt.y});
                }
                const bool closed = p.kind == BAMBOO_NATIVE_PRIMITIVE_POLYGON ||
                                    p.closed != 0;
                if (p.has_fill && (p.kind == BAMBOO_NATIVE_PRIMITIVE_POLYGON ||
                                   (closed && p.point_count >= 3))) {
                    canvas.set_fill(to_color(p.fill));
                    canvas.fill_polygon(pts);
                }
                if (p.has_stroke) {
                    canvas.set_stroke(to_color(p.stroke));
                    canvas.stroke_polygon(pts, closed);
                }
                break;
            }
            case BAMBOO_NATIVE_PRIMITIVE_TEXT: {
                if (!p.text || p.text_length == 0) break;
                if (p.text_length > BAMBOO_NATIVE_MAX_TEXT_BYTES) {
                    return fail(error, "primitives: text_length exceeds limit at index " +
                                           std::to_string(i));
                }
                if (!p.has_fill && p.has_stroke) canvas.set_fill(to_color(p.stroke));
                const float font_size =
                    std::isfinite(p.font_size) && p.font_size > 0.0f
                        ? std::clamp(p.font_size, 1.0f, 4096.0f)
                        : canvas::kCanvasDefaultFontSize;
                canvas.set_font(font_size, p.bold != 0);
                switch (p.text_align) {
                    case BAMBOO_NATIVE_TEXT_ALIGN_CENTER:
                        canvas.set_text_align(canvas::CanvasTextAlign::Center);
                        break;
                    case BAMBOO_NATIVE_TEXT_ALIGN_RIGHT:
                        canvas.set_text_align(canvas::CanvasTextAlign::Right);
                        break;
                    case BAMBOO_NATIVE_TEXT_ALIGN_LEFT:
                    default:
                        canvas.set_text_align(canvas::CanvasTextAlign::Left);
                        break;
                }
                canvas.fill_text(std::string_view(p.text, p.text_length), p.x, p.y);
                break;
            }
            default:
                return fail(error, "primitives: unknown kind at index " + std::to_string(i));
        }
    }
    canvas.request_redraw();
    return true;
}

} // namespace bamboo::native::detail
