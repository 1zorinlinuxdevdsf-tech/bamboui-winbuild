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
// Native Canvas2D: imperative CPU API that records a flat list of vector
// primitives (transformed, clipped, flattened) which the renderer compiles
// into the existing SDF/triangle/glyph/image batches. No CPU rasterizer and
// no framebuffer copy: static canvases are cached by the retained scene and
// animated ones repaint only their node rect at paint_hz.

#include <bamboo/ui/color.hpp>
#include <bamboo/ui/custom_paint.hpp>

#include <cstdint>
#include <functional>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace bamboo::canvas {

inline constexpr float kCanvasDefaultLineWidth = 1.0f;
inline constexpr float kCanvasDefaultFontSize = 14.0f;
inline constexpr float kCanvasMinFontSize = 1.0f;

struct CanvasPoint {
    float x = 0.0f, y = 0.0f;
};

struct CanvasRect {
    float x = 0.0f, y = 0.0f, w = 0.0f, h = 0.0f;
};

struct GradientStop {
    float offset = 0.0f;
    Color color = colors::white;
};

enum class PaintKind : uint8_t { None, Solid, LinearGradient, RadialGradient };

struct Gradient {
    enum class Kind : uint8_t { Linear, Radial };
    Kind kind = Kind::Linear;
    // Linear: p0 -> p1; Radial: centre + radius (r0/r1 rings).
    float x0 = 0.0f, y0 = 0.0f, x1 = 0.0f, y1 = 0.0f;
    float cx = 0.0f, cy = 0.0f, radius = 0.0f;
    float r0 = 0.0f, r1 = 0.0f;
    std::vector<GradientStop> stops{};
};

struct Paint {
    PaintKind kind = PaintKind::None;
    Color color = colors::white;
    Gradient gradient{};

    [[nodiscard]] static Paint none() { return {}; }
    [[nodiscard]] static Paint solid(Color c) {
        Paint p;
        p.kind = PaintKind::Solid;
        p.color = c;
        return p;
    }
    [[nodiscard]] static Paint linear(float x0, float y0, float x1, float y1,
                                      std::vector<GradientStop> stops) {
        Paint p;
        p.kind = PaintKind::LinearGradient;
        p.gradient.kind = Gradient::Kind::Linear;
        p.gradient.x0 = x0; p.gradient.y0 = y0; p.gradient.x1 = x1; p.gradient.y1 = y1;
        p.gradient.stops = std::move(stops);
        return p;
    }
    [[nodiscard]] static Paint radial(float cx, float cy, float r,
                                      std::vector<GradientStop> stops) {
        Paint p;
        p.kind = PaintKind::RadialGradient;
        p.gradient.kind = Gradient::Kind::Radial;
        p.gradient.cx = cx; p.gradient.cy = cy;
        p.gradient.radius = r; p.gradient.r1 = r;
        p.gradient.stops = std::move(stops);
        return p;
    }
};

enum class CanvasTextAlign : uint8_t { Left, Center, Right };

enum class PrimitiveKind : uint8_t {
    Rect,
    RoundRect,
    Ellipse,
    Line,
    Polygon,
    Polyline,
    Text,
    Image,
};

// One flattened, styled primitive in canvas/node-local coordinates. The
// renderer turns these into RectInstance (SDF), triangles (polygons/strokes),
// GlyphInstance (text) and ImageInstance (images).
struct Primitive {
    PrimitiveKind kind = PrimitiveKind::Rect;
    Paint fill{};
    Paint stroke{};
    float stroke_width = kCanvasDefaultLineWidth;
    bool has_fill = false;
    bool has_stroke = false;
    float opacity = 1.0f;
    CanvasRect clip{};
    bool has_clip = false;
    CanvasRect rect{};
    float radius = 0.0f;
    float x0 = 0.0f, y0 = 0.0f, x1 = 0.0f, y1 = 0.0f;
    std::vector<CanvasPoint> points{};
    bool closed = true;
    // Text
    std::string text{};
    float font_size = kCanvasDefaultFontSize;
    bool bold = false;
    CanvasTextAlign text_align = CanvasTextAlign::Left;
    // Image
    std::string image_path{};
    std::string image_key{};
    std::shared_ptr<const std::vector<uint8_t>> image_rgba{};
    int image_width = 0;
    int image_height = 0;
    uint64_t image_generation = 0;
    CanvasRect image_dst{};
};

class Canvas2D;

class Canvas2D final : public CustomPaintSource, public std::enable_shared_from_this<Canvas2D> {
public:
    Canvas2D();

    // ── CustomPaintSource ──────────────────────────────────────────────────
    [[nodiscard]] CustomPaintKind kind() const override { return CustomPaintKind::Canvas2D; }
    [[nodiscard]] uint64_t content_signature(double now_seconds) const override;
    [[nodiscard]] float paint_hz() const override { return m_paint_hz; }
    [[nodiscard]] bool animated() const override;
    [[nodiscard]] bool uses_pointer() const override { return false; }
    void prepare(double now_seconds) const override;

    // ── Recording lifecycle ────────────────────────────────────────────────
    void clear();
    void request_redraw();
    [[nodiscard]] uint64_t revision() const { return m_revision; }
    [[nodiscard]] const std::vector<Primitive>& primitives() const { return m_primitives; }

    // Refresh modes: manual request_redraw(), or paint_hz with a frame
    // callback called once per due tick. With paint_hz 0 the canvas is static
    // and cached by the retained scene until revision changes.
    void set_paint_hz(float hz);
    void set_animation_callback(std::function<void(Canvas2D&, double)> callback);
    void set_paused(bool paused);
    [[nodiscard]] bool paused() const { return m_paused; }

    // ── State ──────────────────────────────────────────────────────────────
    void save();
    void restore();
    void reset_state();
    void translate(float x, float y);
    void scale(float sx, float sy);
    void rotate(float radians);
    void set_transform(float a, float b, float c, float d, float e, float f);
    void reset_transform();
    void set_global_alpha(float alpha);
    [[nodiscard]] float global_alpha() const { return m_state.alpha; }
    void set_clip_rect(float x, float y, float w, float h);
    void reset_clip();
    void set_fill(Paint paint);
    void set_fill(Color color) { set_fill(Paint::solid(color)); }
    void set_stroke(Paint paint);
    void set_stroke(Color color) { set_stroke(Paint::solid(color)); }
    void set_line_width(float width);
    void set_fill_linear(float x0, float y0, float x1, float y1,
                         std::vector<GradientStop> stops);
    void set_fill_radial(float cx, float cy, float radius, std::vector<GradientStop> stops);
    void set_font(float size, bool bold = false);
    void set_text_align(CanvasTextAlign align);
    void set_font_family(std::string family) { m_state.font_family = std::move(family); }

    // ── Immediate primitives ───────────────────────────────────────────────
    void fill_rect(float x, float y, float w, float h);
    void fill_round_rect(float x, float y, float w, float h, float radius);
    void stroke_rect(float x, float y, float w, float h, float radius = 0.0f);
    void fill_circle(float cx, float cy, float radius);
    void stroke_circle(float cx, float cy, float radius);
    void fill_ellipse(float cx, float cy, float rx, float ry);
    void stroke_ellipse(float cx, float cy, float rx, float ry);
    void draw_line(float x0, float y0, float x1, float y1);
    void fill_polygon(std::span<const CanvasPoint> points);
    void stroke_polygon(std::span<const CanvasPoint> points, bool closed = true);

    // ── Paths ──────────────────────────────────────────────────────────────
    void begin_path();
    void move_to(float x, float y);
    void line_to(float x, float y);
    void quadratic_to(float cx, float cy, float x, float y);
    void cubic_to(float c1x, float c1y, float c2x, float c2y, float x, float y);
    void arc(float cx, float cy, float radius, float start_rad, float end_rad,
             bool ccw = false);
    void close_path();
    void rect_path(float x, float y, float w, float h);
    void round_rect_path(float x, float y, float w, float h, float radius);
    void circle_path(float cx, float cy, float radius);
    void fill();
    void stroke();

    // ── Text (existing HarfBuzz/FreeType/atlas stack) ──────────────────────
    // y is the baseline, like HTML Canvas2D.
    void fill_text(std::string_view text, float x, float y);
    [[nodiscard]] float measure_text(std::string_view text) const;

    // ── Images (existing ImageCache / dynamic texture path) ────────────────
    void draw_image(std::string path, float x, float y, float w, float h);
    void draw_image_rgba(std::string key, std::shared_ptr<const std::vector<uint8_t>> rgba,
                         int width, int height, uint64_t generation, float x, float y, float w,
                         float h);

    // Gradient sampling used by tests and CPU consumers.
    [[nodiscard]] static Color sample_paint(const Paint& paint, float x, float y);

private:
    struct State {
        float a = 1.0f, b = 0.0f, c = 0.0f, d = 1.0f, e = 0.0f, f = 0.0f;
        float alpha = 1.0f;
        Paint fill = Paint::solid(colors::white);
        Paint stroke = Paint::solid(colors::white);
        float line_width = kCanvasDefaultLineWidth;
        float font_size = kCanvasDefaultFontSize;
        bool bold = false;
        CanvasTextAlign text_align = CanvasTextAlign::Left;
        std::string font_family{};
        CanvasRect clip{};
        bool has_clip = false;
    };
    struct SubPath {
        std::vector<CanvasPoint> points{};
        bool closed = false;
    };

    CanvasPoint transform_point(float x, float y) const;
    CanvasPoint transform_vector(float x, float y) const;
    void transform_rect(float x, float y, float w, float h, CanvasRect& out,
                        bool& axis_aligned) const;
    void transform_paint(Paint& paint) const;
    float transform_scale() const;
    void emit_fill_geometry(PrimitiveKind kind, float x, float y, float w, float h,
                            float radius, std::span<const CanvasPoint> local_points,
                            bool ellipse, float cx, float cy, float rx, float ry);
    void finish_fill_primitive(const Primitive& prim);
    void emit_path_fill_or_stroke(bool do_fill, bool do_stroke);
    void push_primitive(Primitive prim);

    mutable std::vector<Primitive> m_primitives{};
    mutable uint64_t m_revision = 1;
    State m_state{};
    std::vector<State> m_stack{};
    std::vector<SubPath> m_path{};
    float m_paint_hz = 0.0f;
    bool m_paused = false;
    mutable double m_last_tick = -1.0;
    std::function<void(Canvas2D&, double)> m_frame_callback{};
};

} // namespace bamboo::canvas

namespace bamboo {
// Convenience alias: `using namespace bamboo;` users can write canvas::Canvas2D
// without also spelling the nested bamboo::canvas namespace twice.
} // namespace bamboo
