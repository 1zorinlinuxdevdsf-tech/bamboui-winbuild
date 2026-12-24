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

// Compiles Canvas2D primitives into the existing renderer batches: SDF rects
// (fill/border/gradients/ellipse), triangle polygons/strokes, glyph quads via
// the shared text stack and raster images via ImageCache.

#include "renderer.hpp"

#include <bamboo/canvas/Canvas2D.hpp>
#include <bamboo/gpu/InstancedShapes.hpp>
#include <bamboo/ui/clip_path.hpp>
#include <bamboo/ui/transform.hpp>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <map>
#include <vector>

namespace bamboo::render {

namespace {

constexpr float kMinCanvasTextSize = 1.0f;
constexpr int kMaxCanvasClipPolygonPoints = 6;
constexpr int kGlyphSubpixelBins = 4;
constexpr const char* kCanvasDynamicImageKey = "canvas";
constexpr float kColorChannelMax = 255.0f;

struct Pt {
    float x = 0.0f, y = 0.0f;
};

struct TriIdx {
    int a = 0, b = 0, c = 0;
};

struct ColoredVertex {
    float x = 0.0f, y = 0.0f;
    Color color{};
};

void write_premul(float out[4], Color c, float opacity) {
    const float a = std::clamp(float(c.a) / kColorChannelMax * opacity, 0.0f, 1.0f);
    out[0] = float(c.r) / kColorChannelMax * a;
    out[1] = float(c.g) / kColorChannelMax * a;
    out[2] = float(c.b) / kColorChannelMax * a;
    out[3] = a;
}

void write_clip_fields(float out[4], const Rect& clip, bool has_clip) {
    if (!has_clip) {
        out[0] = out[1] = out[2] = out[3] = 0.0f;
        return;
    }
    out[0] = clip.x;
    out[1] = clip.y;
    out[2] = clip.w;
    out[3] = clip.h;
}

float cross2(const Pt& a, const Pt& b, const Pt& c) {
    return (b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x);
}

bool point_in_triangle(const Pt& p, const Pt& a, const Pt& b, const Pt& c) {
    const float c1 = cross2(a, b, p);
    const float c2 = cross2(b, c, p);
    const float c3 = cross2(c, a, p);
    const bool neg = c1 < 0.0f || c2 < 0.0f || c3 < 0.0f;
    const bool pos = c1 > 0.0f || c2 > 0.0f || c3 > 0.0f;
    return !(neg && pos);
}

std::vector<Pt> clip_polygon_rect(const std::vector<Pt>& input, const Rect& clip) {
    if (input.empty() || clip.w <= 0.0f || clip.h <= 0.0f) return {};
    std::vector<Pt> poly = input;
    auto inside = [&](const Pt& p, int edge) {
        switch (edge) {
            case 0: return p.x >= clip.x;
            case 1: return p.x <= clip.x + clip.w;
            case 2: return p.y >= clip.y;
            default: return p.y <= clip.y + clip.h;
        }
    };
    auto intersect = [&](const Pt& a, const Pt& b, int edge) {
        float t = 0.0f;
        switch (edge) {
            case 0: t = (clip.x - a.x) / ((b.x - a.x) != 0.0f ? (b.x - a.x) : 1e-6f); break;
            case 1: t = (clip.x + clip.w - a.x) / ((b.x - a.x) != 0.0f ? (b.x - a.x) : 1e-6f); break;
            case 2: t = (clip.y - a.y) / ((b.y - a.y) != 0.0f ? (b.y - a.y) : 1e-6f); break;
            default: t = (clip.y + clip.h - a.y) / ((b.y - a.y) != 0.0f ? (b.y - a.y) : 1e-6f); break;
        }
        return Pt{a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t};
    };
    for (int edge = 0; edge < 4; ++edge) {
        std::vector<Pt> out;
        if (poly.empty()) return {};
        for (size_t i = 0; i < poly.size(); ++i) {
            const Pt cur = poly[i];
            const Pt prev = poly[(i + poly.size() - 1) % poly.size()];
            const bool cur_in = inside(cur, edge);
            const bool prev_in = inside(prev, edge);
            if (cur_in != prev_in) out.push_back(intersect(prev, cur, edge));
            if (cur_in) out.push_back(cur);
        }
        poly.swap(out);
    }
    return poly;
}

bool triangulate(const std::vector<Pt>& input, std::vector<TriIdx>& out) {
    out.clear();
    if (input.size() < 3) return false;
    std::vector<Pt> poly = input;
    float area = 0.0f;
    for (size_t i = 0; i < poly.size(); ++i) {
        const Pt& a = poly[i];
        const Pt& b = poly[(i + 1) % poly.size()];
        area += a.x * b.y - b.x * a.y;
    }
    if (std::fabs(area) < 1e-6f) return false;
    if (area < 0.0f) std::reverse(poly.begin(), poly.end());
    std::vector<int> idx(poly.size());
    for (size_t i = 0; i < poly.size(); ++i) idx[i] = int(i);
    int guard = 0;
    const int max_guard = int(poly.size() * poly.size() + 32);
    while (idx.size() > 3 && guard++ < max_guard) {
        bool clipped = false;
        const int n = int(idx.size());
        for (int i = 0; i < n; ++i) {
            const int i0 = idx[(i + n - 1) % n];
            const int i1 = idx[i];
            const int i2 = idx[(i + 1) % n];
            const Pt& pa = poly[size_t(i0)];
            const Pt& pb = poly[size_t(i1)];
            const Pt& pc = poly[size_t(i2)];
            if (cross2(pa, pb, pc) <= 1e-6f) continue;
            bool contains = false;
            for (int k = 0; k < n; ++k) {
                const int ik = idx[size_t(k)];
                if (ik == i0 || ik == i1 || ik == i2) continue;
                if (point_in_triangle(poly[size_t(ik)], pa, pb, pc)) {
                    contains = true;
                    break;
                }
            }
            if (contains) continue;
            out.push_back({i0, i1, i2});
            idx.erase(idx.begin() + i);
            clipped = true;
            break;
        }
        if (!clipped) break;
    }
    if (idx.size() == 3) out.push_back({idx[0], idx[1], idx[2]});
    return !out.empty();
}

void append_tri_vertex(std::vector<float>& tris, const ColoredVertex& v, float opacity,
                       float m0, float m1, float m2) {
    const float a = std::clamp(float(v.color.a) / kColorChannelMax * opacity, 0.0f, 1.0f);
    const float pr = float(v.color.r) / kColorChannelMax * a;
    const float pg = float(v.color.g) / kColorChannelMax * a;
    const float pb = float(v.color.b) / kColorChannelMax * a;
    tris.push_back(v.x);
    tris.push_back(v.y);
    tris.push_back(pr);
    tris.push_back(pg);
    tris.push_back(pb);
    tris.push_back(a);
    tris.push_back(m0);
    tris.push_back(m1);
    tris.push_back(m2);
}

std::vector<ColoredVertex> clip_colored_poly(const std::vector<ColoredVertex>& input,
                                             const Rect& clip) {
    if (input.empty()) return {};
    std::vector<ColoredVertex> poly = input;
    auto inside = [&](const ColoredVertex& p, int edge) {
        switch (edge) {
            case 0: return p.x >= clip.x;
            case 1: return p.x <= clip.x + clip.w;
            case 2: return p.y >= clip.y;
            default: return p.y <= clip.y + clip.h;
        }
    };
    auto intersect = [&](const ColoredVertex& a, const ColoredVertex& b, int edge) {
        float t = 0.0f;
        switch (edge) {
            case 0: t = (clip.x - a.x) / ((b.x - a.x) != 0.0f ? (b.x - a.x) : 1e-6f); break;
            case 1: t = (clip.x + clip.w - a.x) / ((b.x - a.x) != 0.0f ? (b.x - a.x) : 1e-6f); break;
            case 2: t = (clip.y - a.y) / ((b.y - a.y) != 0.0f ? (b.y - a.y) : 1e-6f); break;
            default: t = (clip.y + clip.h - a.y) / ((b.y - a.y) != 0.0f ? (b.y - a.y) : 1e-6f); break;
        }
        t = std::clamp(t, 0.0f, 1.0f);
        ColoredVertex out;
        out.x = a.x + (b.x - a.x) * t;
        out.y = a.y + (b.y - a.y) * t;
        out.color = Color{
            uint8_t(std::clamp(float(a.color.r) + (float(b.color.r) - float(a.color.r)) * t, 0.0f, kColorChannelMax)),
            uint8_t(std::clamp(float(a.color.g) + (float(b.color.g) - float(a.color.g)) * t, 0.0f, kColorChannelMax)),
            uint8_t(std::clamp(float(a.color.b) + (float(b.color.b) - float(a.color.b)) * t, 0.0f, kColorChannelMax)),
            uint8_t(std::clamp(float(a.color.a) + (float(b.color.a) - float(a.color.a)) * t, 0.0f, kColorChannelMax)),
        };
        return out;
    };
    for (int edge = 0; edge < 4; ++edge) {
        std::vector<ColoredVertex> out;
        if (poly.empty()) return {};
        for (size_t i = 0; i < poly.size(); ++i) {
            const ColoredVertex cur = poly[i];
            const ColoredVertex prev = poly[(i + poly.size() - 1) % poly.size()];
            const bool cur_in = inside(cur, edge);
            const bool prev_in = inside(prev, edge);
            if (cur_in != prev_in) out.push_back(intersect(prev, cur, edge));
            if (cur_in) out.push_back(cur);
        }
        poly.swap(out);
    }
    return poly;
}

template <typename Inst>
void write_cp_for_rect(Inst& instance, const ClipPath& path, const Rect& node_box) {
    instance.cp_a[0] = 0.0f;
    if (!path.enabled()) return;
    const ResolvedClipPath cp = resolve_clip_path(path, node_box.w, node_box.h);
    instance.cp_box[0] = node_box.x;
    instance.cp_box[1] = node_box.y;
    instance.cp_box[2] = node_box.w;
    instance.cp_box[3] = node_box.h;
    switch (cp.kind) {
        case ClipPathKind::None:
            instance.cp_a[0] = 0.0f;
            break;
        case ClipPathKind::Inset:
            instance.cp_a[0] = 1.0f;
            instance.cp_b[1] = cp.inset[3];
            instance.cp_b[2] = cp.inset[0];
            instance.cp_b[3] = cp.inset[1];
            instance.cp_c[0] = cp.inset[2];
            break;
        case ClipPathKind::Circle:
            instance.cp_a[0] = 2.0f;
            instance.cp_a[1] = cp.cx;
            instance.cp_a[2] = cp.cy;
            instance.cp_a[3] = cp.rx;
            instance.cp_b[0] = cp.rx;
            break;
        case ClipPathKind::Ellipse:
            instance.cp_a[0] = 3.0f;
            instance.cp_a[1] = cp.cx;
            instance.cp_a[2] = cp.cy;
            instance.cp_a[3] = cp.rx;
            instance.cp_b[0] = cp.ry;
            break;
        case ClipPathKind::Polygon: {
            instance.cp_a[0] = 4.0f;
            const int count = std::min(cp.point_count, kMaxCanvasClipPolygonPoints);
            instance.cp_c[1] = float(count);
            float flat[12]{};
            for (int i = 0; i < count; ++i) {
                flat[i * 2] = cp.points[i * 2];
                flat[i * 2 + 1] = cp.points[i * 2 + 1];
            }
            instance.cp_p0[0] = flat[0]; instance.cp_p0[1] = flat[1];
            instance.cp_p0[2] = flat[2]; instance.cp_p0[3] = flat[3];
            instance.cp_p1[0] = flat[4]; instance.cp_p1[1] = flat[5];
            instance.cp_p1[2] = flat[6]; instance.cp_p1[3] = flat[7];
            instance.cp_p2[0] = flat[8]; instance.cp_p2[1] = flat[9];
            instance.cp_p2[2] = flat[10]; instance.cp_p2[3] = flat[11];
            break;
        }
    }
}

void write_gradient_fields(float from[4], float to[4], float axis[4], float mid0[4],
                           float mid1[4], float pos[4], float info[4], const Gradient& g,
                           float alpha) {
    Color stops[4] = {};
    float positions[4] = {0.0f, 1.0f, 0.0f, 0.0f};
    int count = 2;
    if (g.stop_count >= 2 && g.stops[0].color.a + g.stops[1].color.a > 0) {
        count = std::min(g.stop_count, 4);
        for (int i = 0; i < count; ++i) {
            stops[i] = g.stops[i].color;
            positions[i] = g.stops[i].has_position ? g.stops[i].position
                                                    : float(i) / float(count - 1);
        }
    } else {
        stops[0] = g.from;
        stops[1] = g.to;
        positions[0] = 0.0f;
        positions[1] = 1.0f;
    }
    const bool radial = g.kind == GradientKind::Radial;
    Color q0 = stops[0], q1 = stops[count - 1];
    Color m0 = stops[count > 2 ? 1 : 0];
    Color m1 = stops[count > 3 ? 2 : count - 1];
    if (count == 3) {
        m0 = stops[1];
        pos[0] = positions[0]; pos[1] = positions[1]; pos[2] = positions[2]; pos[3] = positions[2];
    } else if (count == 4) {
        pos[0] = positions[0]; pos[1] = positions[1]; pos[2] = positions[2]; pos[3] = positions[3];
    } else {
        pos[0] = positions[0]; pos[1] = positions[1];
        pos[2] = positions[1]; pos[3] = positions[1];
    }
    write_premul(from, q0, alpha);
    write_premul(to, q1, alpha);
    write_premul(mid0, m0, alpha);
    write_premul(mid1, m1, alpha);
    info[0] = radial ? 1.0f : 0.0f;
    info[1] = float(count);
    info[2] = 0.0f;
    info[3] = 0.0f;
    if (radial) {
        axis[0] = g.radial_cx / 100.0f;
        axis[1] = g.radial_cy / 100.0f;
        axis[2] = g.radial_rx / 100.0f;
        axis[3] = g.radial_ry / 100.0f;
    } else {
        const float rad = g.angle * 3.14159265358979323846f / 180.0f;
        axis[0] = std::cos(rad);
        axis[1] = std::sin(rad);
    }
}

bool project_quad_canvas(float q0[4], float q1[4], float qw[4], const Rect& r, const Mat4& m) {
    const float xs[4] = {r.x, r.x + r.w, r.x + r.w, r.x};
    const float ys[4] = {r.y, r.y, r.y + r.h, r.y + r.h};
    float px[4], py[4], pw[4];
    for (int i = 0; i < 4; ++i) {
        const Point3 p = transform_point(m, xs[i], ys[i], 0.0f);
        if (p.w <= 0.0001f) return false;
        const float inv = 1.0f / p.w;
        px[i] = p.x * inv;
        py[i] = p.y * inv;
        pw[i] = p.w;
    }
    q0[0] = px[0]; q0[1] = py[0]; q0[2] = px[1]; q0[3] = py[1];
    q1[0] = px[2]; q1[1] = py[2]; q1[2] = px[3]; q1[3] = py[3];
    qw[0] = pw[0]; qw[1] = pw[1]; qw[2] = pw[2]; qw[3] = pw[3];
    return true;
}

thread_local std::vector<Pt> t_clip;
thread_local std::vector<Pt> t_tmp_points;
thread_local std::vector<TriIdx> t_tris;
thread_local std::vector<ColoredVertex> t_colored;
thread_local std::vector<bamboo::gpu::AaPoint> t_aa_points;

} // namespace

void Renderer::paint_canvas_batches(const canvas::Canvas2D& canvas, const Rect& box,
                                    const Rect& layout_rect, const Style& paint_style,
                                    float opacity, bool any_xform, const Mat4& node_xform,
                                    const Rect& clip, bool has_clip, float scale,
                                    double now_seconds, std::vector<RectInstance>& rects,
                                    std::vector<GlyphInstance>& glyphs,
                                    std::vector<ImageInstance>& images,
                                    std::vector<ImageInstance>& rasters,
                                    std::vector<const ImageCache::Frame*>& raster_images,
                                    std::vector<float>& tris,
                                    bamboo::gpu::AaInstanceList& aa) {
    if (opacity <= 0.001f) return;
    const float lsx = layout_rect.w > 1e-5f ? box.w / layout_rect.w : 1.0f;
    const float lsy = layout_rect.h > 1e-5f ? box.h / layout_rect.h : 1.0f;
    const float avg_scale = (std::fabs(lsx) + std::fabs(lsy)) * 0.5f;
    auto map_pt = [&](float lx, float ly) -> Pt {
        return {box.x + lx * lsx, box.y + ly * lsy};
    };
    auto map_rect = [&](const canvas::CanvasRect& r) -> Rect {
        const Pt p0 = map_pt(r.x, r.y);
        return {p0.x, p0.y, r.w * lsx, r.h * lsy};
    };
    const Rect node_local_clip{0.0f, 0.0f, layout_rect.w, layout_rect.h};

    auto emit_tri = [&](const ColoredVertex& a, const ColoredVertex& b,
                        const ColoredVertex& c, float prim_opacity, float m0, float m1,
                        float m2) {
        ColoredVertex pa = a, pb = b, pc = c;
        if (any_xform) {
            auto project = [&](ColoredVertex& v) -> bool {
                const Point3 p = transform_point(node_xform, v.x, v.y, 0.0f);
                if (p.w <= 0.0001f) return false;
                v.x = p.x / p.w;
                v.y = p.y / p.w;
                return true;
            };
            if (!project(pa) || !project(pb) || !project(pc)) return;
        }
        if (any_xform && has_clip) {
            t_colored.clear();
            t_colored = {pa, pb, pc};
            const std::vector<ColoredVertex> clipped = clip_colored_poly(t_colored, clip);
            for (size_t i = 1; i + 1 < clipped.size(); ++i) {
                append_tri_vertex(tris, clipped[0], opacity * prim_opacity, 1, 1, 1);
                append_tri_vertex(tris, clipped[i], opacity * prim_opacity, 1, 1, 1);
                append_tri_vertex(tris, clipped[i + 1], opacity * prim_opacity, 1, 1, 1);
            }
            return;
        }
        append_tri_vertex(tris, pa, opacity * prim_opacity, m0, m1, m2);
        append_tri_vertex(tris, pb, opacity * prim_opacity, m0, m1, m2);
        append_tri_vertex(tris, pc, opacity * prim_opacity, m0, m1, m2);
    };

    auto sample_vertex_color = [](const canvas::Paint& paint, float lx, float ly) -> Color {
        if (paint.kind == canvas::PaintKind::Solid) return paint.color;
        return canvas::Canvas2D::sample_paint(paint, lx, ly);
    };

    auto intersect_r = [](const Rect& a, const Rect& b) {
        const float x0 = std::max(a.x, b.x);
        const float y0 = std::max(a.y, b.y);
        const float x1 = std::min(a.x + a.w, b.x + b.w);
        const float y1 = std::min(a.y + a.h, b.y + b.h);
        return Rect{x0, y0, std::max(0.0f, x1 - x0), std::max(0.0f, y1 - y0)};
    };
    auto local_clip_for = [&](const canvas::Primitive& prim) -> Rect {
        Rect local = node_local_clip;
        if (!any_xform && has_clip && std::fabs(lsx) > 1e-6f && std::fabs(lsy) > 1e-6f) {
            const Rect ancestor_local{(clip.x - box.x) / lsx, (clip.y - box.y) / lsy,
                                      clip.w / lsx, clip.h / lsy};
            local = intersect_r(local, ancestor_local);
        }
        if (prim.has_clip) {
            local.x = std::max(local.x, prim.clip.x);
            local.y = std::max(local.y, prim.clip.y);
            const float ex = std::min(local.x + local.w, prim.clip.x + prim.clip.w);
            const float ey = std::min(local.y + local.h, prim.clip.y + prim.clip.h);
            local.w = std::max(0.0f, ex - local.x);
            local.h = std::max(0.0f, ey - local.y);
        }
        return local;
    };

    auto emit_polygon_fill = [&](const canvas::Primitive& prim,
                                 const std::vector<canvas::CanvasPoint>& local_points) {
        if (!prim.has_fill || prim.fill.kind == canvas::PaintKind::None) return;
        if (local_points.size() < 3) return;
        const Rect lclip = local_clip_for(prim);
        if (lclip.w <= 0.0f || lclip.h <= 0.0f) return;
        t_tmp_points.clear();
        t_tmp_points.reserve(local_points.size());
        for (const auto& p : local_points) t_tmp_points.push_back({p.x, p.y});
        t_clip = clip_polygon_rect(t_tmp_points, lclip);
        if (t_clip.size() < 3) return;
        if (!triangulate(t_clip, t_tris)) return;
        // Edge boundary mask: edges shared by two triangles are internal.
        auto key_of = [](const Pt& a, const Pt& b) {
            long long ax = (long long)std::lround(a.x * 8.0f);
            long long ay = (long long)std::lround(a.y * 8.0f);
            long long bx = (long long)std::lround(b.x * 8.0f);
            long long by = (long long)std::lround(b.y * 8.0f);
            if (ax > bx || (ax == bx && ay > by)) {
                std::swap(ax, bx);
                std::swap(ay, by);
            }
            return std::pair<std::pair<long long, long long>,
                             std::pair<long long, long long>>{{ax, ay}, {bx, by}};
        };
        std::map<decltype(key_of(t_clip[0], t_clip[0])), int> edges;
        for (const TriIdx& t : t_tris) {
            edges[key_of(t_clip[size_t(t.a)], t_clip[size_t(t.b)])]++;
            edges[key_of(t_clip[size_t(t.b)], t_clip[size_t(t.c)])]++;
            edges[key_of(t_clip[size_t(t.c)], t_clip[size_t(t.a)])]++;
        }
        auto boundary = [&](int i0, int i1) {
            return edges[key_of(t_clip[size_t(i0)], t_clip[size_t(i1)])] == 1 ? 1.0f : 0.0f;
        };
        for (const TriIdx& t : t_tris) {
            const Pt& pa = t_clip[size_t(t.a)];
            const Pt& pb = t_clip[size_t(t.b)];
            const Pt& pc = t_clip[size_t(t.c)];
            ColoredVertex va{pb.x, pb.y, Color{}};
            ColoredVertex vb = va, vc = va;
            auto set_color = [&](ColoredVertex& v, const Pt& p) {
                v.x = p.x; v.y = p.y;
                v.color = sample_vertex_color(prim.fill, p.x, p.y);
                const Pt w = map_pt(p.x, p.y);
                v.x = w.x; v.y = w.y;
            };
            set_color(va, pa);
            set_color(vb, pb);
            set_color(vc, pc);
            // Mask order: opposite vertex a = edge b-c, etc.
            const float m0 = boundary(t.b, t.c);
            const float m1 = boundary(t.c, t.a);
            const float m2 = boundary(t.a, t.b);
            emit_tri(va, vb, vc, prim.opacity, m0, m1, m2);
        }
    };

    auto emit_polyline_stroke = [&](const canvas::Primitive& prim,
                                    const std::vector<canvas::CanvasPoint>& local_points,
                                    bool closed) {
        if (!prim.has_stroke || prim.stroke.kind == canvas::PaintKind::None) return;
        if (local_points.size() < 2) return;
        const float half = std::max(0.5f, prim.stroke_width * 0.5f);
        const Rect lclip = local_clip_for(prim);
        if (lclip.w <= 0.0f || lclip.h <= 0.0f) return;
        auto emit_segment = [&](const canvas::CanvasPoint& a, const canvas::CanvasPoint& b) {
            const float dx = b.x - a.x, dy = b.y - a.y;
            const float len = std::hypot(dx, dy);
            if (len < 1e-5f) return;
            const float nx = -dy / len * half;
            const float ny = dx / len * half;
            std::vector<Pt> quad{{a.x - nx, a.y - ny}, {b.x - nx, b.y - ny},
                                 {b.x + nx, b.y + ny}, {a.x + nx, a.y + ny}};
            t_clip = clip_polygon_rect(quad, lclip);
            if (t_clip.size() < 3) return;
            auto v = [&](const Pt& p) -> ColoredVertex {
                const Pt w = map_pt(p.x, p.y);
                return {w.x, w.y, sample_vertex_color(prim.stroke, p.x, p.y)};
            };
            if (t_clip.size() == 4) {
                const ColoredVertex v0 = v(t_clip[0]);
                const ColoredVertex v1 = v(t_clip[1]);
                const ColoredVertex v2 = v(t_clip[2]);
                const ColoredVertex v3 = v(t_clip[3]);
                emit_tri(v0, v1, v2, prim.opacity, 1.0f, 0.0f, 1.0f);
                emit_tri(v0, v2, v3, prim.opacity, 1.0f, 1.0f, 0.0f);
            } else {
                for (size_t i = 1; i + 1 < t_clip.size(); ++i) {
                    emit_tri(v(t_clip[0]), v(t_clip[i]), v(t_clip[i + 1]), prim.opacity, 1, 1, 1);
                }
            }
        };
        for (size_t i = 0; i + 1 < local_points.size(); ++i)
            emit_segment(local_points[i], local_points[i + 1]);
        if (closed && local_points.size() > 2)
            emit_segment(local_points.back(), local_points.front());
    };

    // Reusable local points buffer for path/polygon primitives.
    thread_local std::vector<canvas::CanvasPoint> local_pts;

    // ── Instanced analytic-AA batch emission (public GPU contract) ───────
    auto make_aa_options = [&](const canvas::Paint& paint, float prim_opacity,
                               bamboo::gpu::AaColor& color0, bamboo::gpu::AaShapeOptions& opts) {
        using namespace bamboo::gpu;
        opts = AaShapeOptions{};
        const float alpha = opacity * prim_opacity;
        if (paint.kind == canvas::PaintKind::Solid) {
            const Color c = paint.color;
            color0 = AaColor::rgba(float(c.r) / 255.0f, float(c.g) / 255.0f,
                                   float(c.b) / 255.0f, float(c.a) / 255.0f);
            opts.opacity = alpha;
            opts.gradient = AaGradient::None;
            return true;
        }
        if (paint.kind == canvas::PaintKind::LinearGradient ||
            paint.kind == canvas::PaintKind::RadialGradient) {
            const auto& g = paint.gradient;
            if (g.stops.size() != 2) return false;
            const float o0 = g.stops[0].offset, o1 = g.stops[1].offset;
            if (o0 > 0.01f || o1 < 0.99f) return false;
            const Color c0 = g.stops[0].color, c1 = g.stops[1].color;
            color0 = AaColor::rgba(float(c0.r) / 255.0f, float(c0.g) / 255.0f,
                                   float(c0.b) / 255.0f, float(c0.a) / 255.0f);
            opts.color_to = AaColor::rgba(float(c1.r) / 255.0f, float(c1.g) / 255.0f,
                                          float(c1.b) / 255.0f, float(c1.a) / 255.0f);
            opts.opacity = alpha;
            if (paint.kind == canvas::PaintKind::LinearGradient) {
                const Pt p0 = map_pt(g.x0, g.y0);
                const Pt p1 = map_pt(g.x1, g.y1);
                opts.gradient = AaGradient::Linear;
                opts.grad_x0 = p0.x; opts.grad_y0 = p0.y;
                opts.grad_x1 = p1.x; opts.grad_y1 = p1.y;
            } else {
                const Pt c = map_pt(g.cx, g.cy);
                opts.gradient = AaGradient::Radial;
                opts.grad_x0 = c.x; opts.grad_y0 = c.y;
                opts.grad_x1 = g.radius * avg_scale;
            }
            return true;
        }
        return false;
    };
    auto set_aa_clip = [&](bool has, const Rect& clip_w) {
        if (has) aa.set_last_clip(clip_w.x, clip_w.y, clip_w.w, clip_w.h);
    };
    auto try_aa_ellipse = [&](const canvas::Primitive& prim, const Rect& clip_w,
                              bool clip_has) -> bool {
        if (any_xform) return false;
        using namespace bamboo::gpu;
        AaColor fill_c{}, stroke_c{};
        AaShapeOptions fill_o{}, stroke_o{};
        if (prim.has_fill && !make_aa_options(prim.fill, prim.opacity, fill_c, fill_o))
            return false;
        if (prim.has_stroke && !make_aa_options(prim.stroke, prim.opacity, stroke_c, stroke_o))
            return false;
        if (!prim.has_fill && !prim.has_stroke) return false;
        const Rect wr = map_rect(prim.rect);
        const float cx = wr.x + wr.w * 0.5f;
        const float cy = wr.y + wr.h * 0.5f;
        const float rx = wr.w * 0.5f;
        const float ry = wr.h * 0.5f;
        if (rx <= 0.0f || ry <= 0.0f) return true;
        if (prim.has_fill) {
            aa.add_ellipse(cx, cy, rx, ry, fill_c, fill_o);
            set_aa_clip(clip_has, clip_w);
        }
        if (prim.has_stroke) {
            stroke_o.stroke_only = true;
            stroke_o.border_width = std::max(0.25f, prim.stroke_width * avg_scale);
            aa.add_ellipse(cx, cy, rx, ry, stroke_c, stroke_o);
            set_aa_clip(clip_has, clip_w);
        }
        return true;
    };
    auto emit_aa_capsule_segment = [&](Pt a, Pt b, float thickness, const bamboo::gpu::AaColor& color,
                                       float prim_opacity, const Rect& clip_w, bool clip_has) {
        bamboo::gpu::AaShapeOptions o;
        o.opacity = opacity * prim_opacity;
        aa.add_capsule(a.x, a.y, b.x, b.y, thickness, color, o);
        set_aa_clip(clip_has, clip_w);
    };
    auto try_aa_polyline = [&](const canvas::Primitive& prim,
                               const std::vector<canvas::CanvasPoint>& local_pts,
                               bool closed, const Rect& clip_w, bool clip_has) -> bool {
        if (any_xform || local_pts.size() < 2) return false;
        const canvas::Paint& paint =
            prim.kind == canvas::PrimitiveKind::Line
                ? (prim.has_stroke ? prim.stroke : prim.fill)
                : prim.stroke;
        if (paint.kind != canvas::PaintKind::Solid) return false;
        const Color c = paint.color;
        const bamboo::gpu::AaColor aac = bamboo::gpu::AaColor::rgba(
            float(c.r) / 255.0f, float(c.g) / 255.0f, float(c.b) / 255.0f,
            float(c.a) / 255.0f);
        const float thickness = std::max(0.25f, prim.stroke_width * avg_scale);
        for (size_t i = 0; i + 1 < local_pts.size(); ++i) {
            const Pt a = map_pt(local_pts[i].x, local_pts[i].y);
            const Pt b = map_pt(local_pts[i + 1].x, local_pts[i + 1].y);
            emit_aa_capsule_segment(a, b, thickness, aac, prim.opacity, clip_w, clip_has);
        }
        if (closed && local_pts.size() > 2) {
            const Pt a = map_pt(local_pts.back().x, local_pts.back().y);
            const Pt b = map_pt(local_pts.front().x, local_pts.front().y);
            emit_aa_capsule_segment(a, b, thickness, aac, prim.opacity, clip_w, clip_has);
        }
        return true;
    };

    for (const canvas::Primitive& prim : canvas.primitives()) {
        if (prim.opacity <= 0.001f) continue;
        // Primitive-level clip (local coords): mapped to world for instance
        // shaders; polygon/tri code clips in local space plus ancestor clip.
        Rect clip_world{};
        bool clip_has = false;
        if (has_clip) {
            clip_world = clip;
            clip_has = true;
        }
        if (!any_xform) {
            clip_world = clip_has ? intersect_r(clip_world, box) : box;
            clip_has = true;
        }
        if (prim.has_clip) {
            const Rect prim_clip_world = map_rect(prim.clip);
            clip_world = clip_has ? intersect_r(clip_world, prim_clip_world) : prim_clip_world;
            clip_has = true;
        }
        if (clip_has && (clip_world.w <= 0.0f || clip_world.h <= 0.0f)) continue;

        // Emit one SDF rect/ellipse instance for fills/strokes.
        auto emit_sdf = [&](canvas::PrimitiveKind kind_hint) {
            const Rect wr = map_rect(prim.rect);
            if (wr.w <= 0.0f || wr.h <= 0.0f) return;
            RectInstance instance{};
            instance.rect[0] = wr.x; instance.rect[1] = wr.y;
            instance.rect[2] = wr.w; instance.rect[3] = wr.h;
            instance.radius[0] = prim.radius * avg_scale;
            instance.radius[1] = instance.radius[0];
            instance.radius[2] = instance.radius[0];
            instance.radius[3] = instance.radius[0];
            if (kind_hint == canvas::PrimitiveKind::Ellipse) {
                instance.shape[0] = 3.0f;
            }
            const float sw = prim.stroke_width * avg_scale;
            instance.params[0] = prim.has_stroke ? sw : 0.0f;
            if (prim.has_fill) {
                if (prim.fill.kind == canvas::PaintKind::Solid) {
                    write_premul(instance.color, prim.fill.color, opacity * prim.opacity);
                } else if (prim.fill.kind == canvas::PaintKind::LinearGradient ||
                           prim.fill.kind == canvas::PaintKind::RadialGradient) {
                    Gradient g{};
                    g.enabled = true;
                    const auto& cg = prim.fill.gradient;
                    if (cg.kind == canvas::Gradient::Kind::Linear) {
                        const Pt p0 = map_pt(cg.x0, cg.y0);
                        const Pt p1 = map_pt(cg.x1, cg.y1);
                        const float u0 = (p0.x - wr.x) / wr.w;
                        const float v0 = (p0.y - wr.y) / wr.h;
                        const float u1 = (p1.x - wr.x) / wr.w;
                        const float v1 = (p1.y - wr.y) / wr.h;
                        const float dx = u1 - u0, dy = v1 - v0;
                        const float len = std::max(std::hypot(dx, dy), 1e-5f);
                        const float ax = dx / len, ay = dy / len;
                        const float s0 = (u0 - 0.5f) * ax + (v0 - 0.5f) * ay + 0.5f;
                        const float s1 = (u1 - 0.5f) * ax + (v1 - 0.5f) * ay + 0.5f;
                        g.kind = GradientKind::Linear;
                        g.angle = std::atan2(ay, ax) * 57.2957795f;
                        g.stop_count = 4;
                        for (int i = 0; i < 4; ++i) {
                            const float t = float(i) / 3.0f;
                            const float lx = cg.x0 + (cg.x1 - cg.x0) * t;
                            const float ly = cg.y0 + (cg.y1 - cg.y0) * t;
                            g.stops[i].color = canvas::Canvas2D::sample_paint(prim.fill, lx, ly);
                            g.stops[i].position =
                                std::clamp(s0 + (s1 - s0) * t, 0.0f, 1.0f);
                            g.stops[i].has_position = true;
                        }
                        g.from = g.stops[0].color;
                        g.to = g.stops[3].color;
                    } else {
                        const Pt c = map_pt(cg.cx, cg.cy);
                        g.kind = GradientKind::Radial;
                        g.radial_cx = (c.x - wr.x) / wr.w * 100.0f;
                        g.radial_cy = (c.y - wr.y) / wr.h * 100.0f;
                        const float radius_world = cg.radius * avg_scale;
                        g.radial_rx = wr.w > 0.0f ? radius_world / wr.w * 100.0f : 100.0f;
                        g.radial_ry = wr.h > 0.0f ? radius_world / wr.h * 100.0f : 100.0f;
                        g.stop_count = 4;
                        for (int i = 0; i < 4; ++i) {
                            const float t = float(i) / 3.0f;
                            const float lx = cg.cx + cg.radius * t;
                            g.stops[i].color = canvas::Canvas2D::sample_paint(prim.fill, lx, cg.cy);
                            g.stops[i].position = t;
                            g.stops[i].has_position = true;
                        }
                        g.from = g.stops[0].color;
                        g.to = g.stops[3].color;
                    }
                    write_gradient_fields(instance.grad_from, instance.grad_to,
                                          instance.grad_axis, instance.grad_mid0,
                                          instance.grad_mid1, instance.grad_pos,
                                          instance.grad_info, g, opacity * prim.opacity);
                    const float rad = g.angle * 3.14159265358979323846f / 180.0f;
                    instance.params[1] = rad;
                    instance.params[2] = 1.0f;
                    if (g.kind == GradientKind::Linear) {
                        instance.grad_axis[0] = std::cos(rad);
                        instance.grad_axis[1] = std::sin(rad);
                    }
                }
            }
            if (prim.has_stroke && prim.stroke.kind == canvas::PaintKind::Solid) {
                write_premul(instance.border_color, prim.stroke.color, opacity * prim.opacity);
            }
            write_clip_fields(instance.clip, clip_world, clip_has);
            if (any_xform) {
                if (project_quad_canvas(instance.quad0, instance.quad1, instance.quadw, wr,
                                        node_xform)) {
                    instance.xform[0] = 1.0f;
                }
            }
            if (paint_style.clip_path.enabled()) {
                write_cp_for_rect(instance, paint_style.clip_path, box);
            }
            rects.push_back(instance);
        };

        switch (prim.kind) {
            case canvas::PrimitiveKind::Rect:
            case canvas::PrimitiveKind::RoundRect:
                if (prim.has_fill && prim.fill.kind != canvas::PaintKind::Solid &&
                    prim.fill.kind != canvas::PaintKind::LinearGradient &&
                    prim.fill.kind != canvas::PaintKind::RadialGradient) {
                    break;
                }
                emit_sdf(prim.kind);
                break;
            case canvas::PrimitiveKind::Ellipse:
                if (prim.has_fill && prim.fill.kind != canvas::PaintKind::Solid &&
                    prim.fill.kind != canvas::PaintKind::LinearGradient &&
                    prim.fill.kind != canvas::PaintKind::RadialGradient) {
                    break;
                }
                if (!try_aa_ellipse(prim, clip_world, clip_has)) emit_sdf(prim.kind);
                break;
            case canvas::PrimitiveKind::Line:
            case canvas::PrimitiveKind::Polyline: {
                local_pts.clear();
                if (prim.kind == canvas::PrimitiveKind::Line) {
                    local_pts.push_back({prim.x0, prim.y0});
                    local_pts.push_back({prim.x1, prim.y1});
                    if (try_aa_polyline(prim, local_pts, false, clip_world, clip_has)) break;
                    canvas::Primitive stroke_only = prim;
                    stroke_only.has_stroke = true;
                    stroke_only.stroke = prim.has_stroke ? prim.stroke : prim.fill;
                    emit_polyline_stroke(stroke_only, local_pts, false);
                } else {
                    local_pts = prim.points;
                    if (try_aa_polyline(prim, local_pts, prim.closed, clip_world, clip_has))
                        break;
                    emit_polyline_stroke(prim, local_pts, prim.closed);
                }
                break;
            }
            case canvas::PrimitiveKind::Polygon: {
                bool routed = false;
                if (!any_xform && prim.points.size() >= 3 &&
                    prim.points.size() <= bamboo::gpu::kAaMaxPolygonPoints) {
                    using namespace bamboo::gpu;
                    AaColor fill_c{};
                    AaShapeOptions fill_o{};
                    AaColor stroke_c{};
                    AaShapeOptions stroke_o{};
                    bool ok = true;
                    if (prim.has_fill)
                        ok = ok && make_aa_options(prim.fill, prim.opacity, fill_c, fill_o);
                    if (prim.has_stroke) {
                        if (prim.stroke.kind != canvas::PaintKind::Solid) ok = false;
                        else {
                            const Color sc = prim.stroke.color;
                            stroke_c = AaColor::rgba(float(sc.r) / 255.0f, float(sc.g) / 255.0f,
                                                     float(sc.b) / 255.0f, float(sc.a) / 255.0f);
                            stroke_o.opacity = opacity * prim.opacity;
                        }
                    }
                    if (ok && (prim.has_fill || prim.has_stroke)) {
                        if (prim.has_fill) {
                            t_aa_points.clear();
                            t_aa_points.reserve(prim.points.size());
                            for (const auto& pt : prim.points) {
                                const Pt w = map_pt(pt.x, pt.y);
                                t_aa_points.push_back(AaPoint{w.x, w.y});
                            }
                            aa.add_polygon(t_aa_points, fill_c, fill_o);
                            set_aa_clip(clip_has, clip_world);
                        }
                        if (prim.has_stroke) {
                            const float thickness =
                                std::max(0.25f, prim.stroke_width * avg_scale);
                            for (size_t i = 0; i < prim.points.size(); ++i) {
                                const auto& pa = prim.points[i];
                                const auto& pb = prim.points[(i + 1) % prim.points.size()];
                                emit_aa_capsule_segment(map_pt(pa.x, pa.y), map_pt(pb.x, pb.y),
                                                        thickness, stroke_c, prim.opacity,
                                                        clip_world, clip_has);
                            }
                        }
                        routed = true;
                    }
                }
                if (routed) break;
                emit_polygon_fill(prim, prim.points);
                if (prim.has_stroke) emit_polyline_stroke(prim, prim.points, true);
                break;
            }
            case canvas::PrimitiveKind::Text: {
                if (prim.text.empty()) break;
                txt::TextProps tp;
                tp.value = prim.text;
                tp.size = std::max(kMinCanvasTextSize, prim.font_size * lsx);
                tp.weight = prim.bold ? FontWeight::Bold : FontWeight::Regular;
                tp.weight_num = prim.bold ? 700.0f : 400.0f;
                tp.wrap = TextWrap::NoWrap;
                tp.line_clamp = 1;
                tp.markdown = false;
                const txt::Layout& lay =
                    txt::layout(txt::default_font(), tp, prim.text, 1.0e9f);
                if (lay.lines.empty()) break;
                const txt::Line& line = lay.lines.front();
                const Pt anchor = map_pt(prim.x0, prim.y0);
                float base_x = anchor.x;
                if (prim.text_align == canvas::CanvasTextAlign::Center)
                    base_x -= line.width * 0.5f;
                else if (prim.text_align == canvas::CanvasTextAlign::Right)
                    base_x -= line.width;
                const float baseline = anchor.y;
                const Color col = prim.fill.kind == canvas::PaintKind::Solid
                                      ? prim.fill.color
                                      : canvas::Canvas2D::sample_paint(prim.fill, prim.x0, prim.y0);
                for (const txt::PlacedGlyph& g : line.glyphs) {
                    constexpr int kBins = kGlyphSubpixelBins;
                    const float device_x = (base_x + g.x) * scale;
                    float origin_x = std::floor(device_x);
                    int bin = int(std::lround((device_x - origin_x) * float(kBins)));
                    if (bin >= kBins) { origin_x += 1.0f; bin = 0; }
                    const txt::FontId font =
                        g.font != txt::kInvalidFont ? g.font : txt::default_font();
                    const GlyphAtlas::Entry* entry = m_atlas.ensure(
                        font, g.glyph, tp.size, scale, tp.weight_num, false,
                        float(bin) / float(kBins));
                    if (!entry || entry->w <= 0.0f || entry->h <= 0.0f) continue;
                    GlyphInstance instance{};
                    instance.rect[0] = origin_x / scale + entry->bx;
                    instance.rect[1] = baseline - entry->by;
                    instance.rect[2] = entry->w;
                    instance.rect[3] = entry->h;
                    instance.uv[0] = entry->u0; instance.uv[1] = entry->v0;
                    instance.uv[2] = entry->u1; instance.uv[3] = entry->v1;
                    write_premul(instance.color, col, opacity * prim.opacity);
                    write_clip_fields(instance.clip, clip_world, clip_has);
                    instance.params[0] = entry->color ? 1.0f : 0.0f;
                    if (any_xform) {
                        const Rect qr{instance.rect[0], instance.rect[1], instance.rect[2],
                                      instance.rect[3]};
                        if (project_quad_canvas(instance.quad0, instance.quad1, instance.quadw,
                                                qr, node_xform)) {
                            instance.params[1] = 1.0f;
                        }
                    }
                    glyphs.push_back(instance);
                }
                if (has_clip && clip_world.w <= 0.0f) break;
                break;
            }
            case canvas::PrimitiveKind::Image: {
                const ImageCache::Entry* entry = nullptr;
                if (prim.image_rgba && prim.image_width > 0 && prim.image_height > 0 &&
                    prim.image_rgba->size() >=
                        size_t(prim.image_width) * size_t(prim.image_height) * 4u) {
                    const std::string key = !prim.image_key.empty() ? prim.image_key
                                                                    : std::string(kCanvasDynamicImageKey);
                    entry = m_image_cache.ensure_dynamic(key, prim.image_rgba->data(),
                                                         prim.image_width, prim.image_height,
                                                         prim.image_generation);
                } else if (!prim.image_path.empty()) {
                    entry = m_image_cache.ensure(prim.image_path);
                }
                const ImageCache::Frame* frame =
                    entry ? m_image_cache.frame(*entry, now_seconds) : nullptr;
                if (!frame || !entry || entry->width <= 0 || entry->height <= 0) break;
                const Rect wr = map_rect(prim.image_dst);
                if (wr.w <= 0.0f || wr.h <= 0.0f) break;
                ImageInstance instance{};
                instance.rect[0] = wr.x; instance.rect[1] = wr.y;
                instance.rect[2] = wr.w; instance.rect[3] = wr.h;
                instance.uv[0] = 0.0f; instance.uv[1] = 0.0f;
                instance.uv[2] = 1.0f; instance.uv[3] = 1.0f;
                write_premul(instance.tint, colors::white, opacity * prim.opacity);
                write_clip_fields(instance.clip, clip_world, clip_has);
                if (any_xform) {
                    if (project_quad_canvas(instance.quad0, instance.quad1, instance.quadw, wr,
                                            node_xform)) {
                        instance.xform[0] = 1.0f;
                    }
                }
                rasters.push_back(instance);
                raster_images.push_back(frame);
                if (entry->animated()) {
                    m_next_animation_time =
                        std::min(m_next_animation_time,
                                 m_image_cache.next_frame_time(*entry, now_seconds));
                }
                break;
            }
        }
    }
    (void)glyphs;
    (void)images;
}

} // namespace bamboo::render
