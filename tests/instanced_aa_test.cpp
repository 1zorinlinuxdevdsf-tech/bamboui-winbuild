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

// Instanced analytic-AA tests: public InstancedShapes API (CPU list + GPU
// batch), fractional coverage from SDF+fwidth, shapes/borders/gradients/clip,
// validation/limits, steady-state no-grow updates, and Canvas2D integration
// through the internal renderer (AA batch readback).

#include <bamboo/gpu/InstancedShapes.hpp>
#include <bamboo/gpu/CommandEncoder.hpp>
#include <bamboo/gpu/Device.hpp>
#include <bamboo/gpu/OffscreenTarget.hpp>
#include <bamboo/gpu/PipelineCache.hpp>
#include <bamboo/gpu/Resources.hpp>

#include "gpu/bridge.hpp"
#include "render/renderer.hpp"
#include <bamboo/canvas/Canvas2D.hpp>
#include <bamboo/components/canvas/CanvasApi.hpp>
#include <bamboo/core/frame.hpp>
#include <bamboo/ui/layout.hpp>
#include <bamboo/ui/theme.hpp>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <functional>
#include <string>
#include <vector>

namespace {
constexpr int kTestW = 128;
constexpr int kTestH = 128;
int g_failures = 0;
void check(bool ok, const char* what) {
    if (!ok) {
        ++g_failures;
        std::printf("FAIL: %s\n", what);
    }
}
bool near(float a, float b, float eps = 1e-3f) { return std::fabs(a - b) <= eps; }
int lum(const std::vector<uint8_t>& px, int w, int x, int y, int channel = 0) {
    const size_t i = (size_t(y) * size_t(w) + size_t(x)) * 4;
    return i + 3 < px.size() ? int(px[i + size_t(channel)]) : 0;
}
int intermediate_count(const std::vector<uint8_t>& px, int lo = 10, int hi = 245) {
    int n = 0;
    for (size_t i = 0; i + 3 < px.size(); i += 4) {
        const int v = px[i];
        if (v > lo && v < hi) ++n;
    }
    return n;
}
int lit_count(const std::vector<uint8_t>& px, int min = 8) {
    int n = 0;
    for (size_t i = 0; i + 3 < px.size(); i += 4) {
        if (px[i] > min || px[i + 1] > min || px[i + 2] > min) ++n;
    }
    return n;
}
} // namespace

int main() {
    using namespace bamboo;
    using namespace bamboo::gpu;
    Theme::set(Theme::dark());

    // ── CPU list validation ────────────────────────────────────────────────
    AaInstanceList list;
    AaColor white = AaColor::rgba(1.0f, 1.0f, 1.0f, 1.0f);
    AaShapeOptions opts;
    opts.opacity = 0.8f;
    const uint32_t i0 = list.add_round_rect(10, 10, 50, 30, 6, white, opts);
    const uint32_t i1 = list.add_ellipse(80, 40, 20, 12, white, opts);
    const uint32_t i2 = list.add_capsule(10, 60, 90, 70, 4, white, opts);
    const uint32_t i3 = list.add_arc(64, 64, 30, 20, 6, 0.0f, 3.14159f, white, opts);
    AaPoint tri[3] = {{0, 0}, {40, 0}, {20, 30}};
    const uint32_t i4 = list.add_polygon(tri, white, opts);
    const uint32_t i5 = list.add_triangle(tri[0], tri[1], tri[2], white, opts);
    check(i0 == 0 && i1 == 1 && i2 == 2 && i3 == 3 && i4 == 4 && i5 == 5 &&
              list.size() == 6,
          "all shape builders append instances");
    check(list.instances()[0].params[0] == float(AaShapeKind::RoundedRect) &&
              list.instances()[1].params[0] == float(AaShapeKind::Ellipse) &&
              list.instances()[2].params[0] == float(AaShapeKind::Capsule) &&
              list.instances()[3].params[0] == float(AaShapeKind::Arc) &&
              list.instances()[5].params[0] == float(AaShapeKind::Triangle),
          "shape kinds encoded in params.x");
    check(near(list.instances()[1].color0[3], 0.8f) &&
              near(list.instances()[1].params[3], 1.0f) &&
              near(list.instances()[1].meta[1], 0.0f),
          "color opacity, aa_width and meta encoded");

    // Rejections with clear counters; invalid shapes never consume a slot.
    const size_t before = list.size();
    check(list.add_round_rect(0, 0, -1, 10, 2, white) == kAaInvalidIndex &&
              list.add_ellipse(0, 0, 10, -2, white) == kAaInvalidIndex &&
              list.add_capsule(0, 0, 10, 0, 0.0f, white) == kAaInvalidIndex &&
              list.add_arc(0, 0, -5, 5, 2, 0, 1, white) == kAaInvalidIndex &&
              list.add_ellipse(NAN, 0, 10, 10, white) == kAaInvalidIndex,
          "invalid shapes are rejected by the CPU batch");
    AaPoint too_many[9] = {{0, 0}, {9, 0}, {9, 9}, {0, 9}, {1, 1},
                           {2, 2}, {3, 3}, {4, 4}, {5, 5}};
    check(list.add_polygon(std::span<const AaPoint>(too_many, 9), white) ==
              kAaInvalidIndex,
          "polygon above 8 points rejected");
    check(list.add_polygon(std::span<const AaPoint>(too_many, 2), white) ==
              kAaInvalidIndex,
          "polygon below 3 points rejected");
    AaPoint nan_pt[3] = {{0, 0}, {NAN, 0}, {1, 1}};
    check(list.add_polygon(nan_pt, white) == kAaInvalidIndex,
          "non-finite polygon rejected");
    check(list.size() == before && list.rejected() == 8, "rejected count and size");
    list.set_last_clip(1, 2, 3, 4);
    check(list.back() && near(list.back()->clip[0], 1) && near(list.back()->clip[2], 3),
          "set_last_clip writes the last instance");

    // ── GPU device ─────────────────────────────────────────────────────────
    std::string gpu_error;
    auto device = Device::create_headless(GpuLimits{}, &gpu_error);
    if (!device || !device->valid()) {
        std::printf("SKIP instanced AA GPU tests: %s\n", gpu_error.c_str());
        std::printf("instanced AA tests: %d failure(s)\n", g_failures);
        return g_failures == 0 ? 0 : 1;
    }

    const int W = kTestW, H = kTestH;
    auto render_scene = [&](const std::function<void(InstancedShapes&)>& build,
                            int width = kTestW, int height = kTestH) {
        OffscreenTarget target =
            device->create_offscreen_target(uint32_t(width), uint32_t(height),
                                            TextureFormat::RGBA8Unorm, false);
        std::string err;
        InstancedShapes batch(*device, 32, TextureFormat::RGBA8Unorm);
        check(batch.valid(), "InstancedShapes initializes on headless device");
        batch.set_resolution(float(width), float(height));
        build(batch);
        check(batch.upload(&err), "batch upload succeeds");
        if (!batch.upload(&err)) std::printf("  upload error: %s\n", err.c_str());
        auto enc = device->create_command_encoder();
        RenderPassDesc rp;
        rp.color_load = LoadOp::Clear;
        rp.clear = {0.0f, 0.0f, 0.0f, 1.0f};
        RenderPass pass = enc->begin_render_pass(target, rp);
        batch.draw(pass);
        pass.end();
        device->submit(*enc);
        return device->read_pixels(target.color_texture());
    };

    // Circle centered at fractional coordinates: edge pixels have fractional
    // analytic coverage (strictly between background and colour).
    std::vector<uint8_t> circle_aa = render_scene([&](InstancedShapes& b) {
        AaShapeOptions o;
        o.aa_width = 1.0f;
        b.add_ellipse(64.25f, 64.25f, 30.0f, 30.0f, white, o);
    });
    check(lum(circle_aa, W, 64, 64) > 240, "circle interior opaque");
    check(lum(circle_aa, W, 4, 4) == 0, "circle exterior empty");
    const int mid_aa = intermediate_count(circle_aa);
    check(mid_aa >= 8, "circle edges produce fractional coverage values");

    std::vector<uint8_t> circle_sharp = render_scene([&](InstancedShapes& b) {
        AaShapeOptions o;
        o.aa_width = 0.08f;
        b.add_ellipse(64.25f, 64.25f, 30.0f, 30.0f, white, o);
    });
    const int mid_sharp = intermediate_count(circle_sharp);
    check(mid_aa > mid_sharp * 2, "wider analytic AA ramp produces more coverage pixels");
    std::vector<uint8_t> circle_soft = render_scene([&](InstancedShapes& b) {
        AaShapeOptions o;
        o.aa_width = 1.0f;
        o.softness = 4.0f;
        b.add_ellipse(64.25f, 64.25f, 30.0f, 30.0f, white, o);
    });
    check(intermediate_count(circle_soft) > mid_aa,
          "softness expands the antialiased edge ramp");

    // Border is only the ring; interior stays empty for stroke_only.
    std::vector<uint8_t> ring = render_scene([&](InstancedShapes& b) {
        AaShapeOptions o;
        o.border_width = 4.0f;
        o.stroke_only = true;
        b.add_ellipse(64.25f, 64.25f, 30.0f, 30.0f, white, o);
    });
    check(lum(ring, W, 64, 64) == 0, "stroke_only ellipse leaves the center empty");
    check(lit_count(ring) > 100, "stroke_only ellipse paints a ring");

    // Each remaining shape renders through its SDF.
    struct ShapeCase {
        const char* name;
        std::function<void(InstancedShapes&)> add;
        int min_lit;
    };
    ShapeCase cases[] = {
        {"rounded_rect", [&](InstancedShapes& b) {
             b.add_round_rect(20.25f, 28.25f, 88.0f, 70.0f, 16.0f, white);
         }, 3000},
        {"capsule", [&](InstancedShapes& b) {
             b.add_capsule(20.25f, 24.25f, 108.25f, 104.25f, 12.0f, white);
         }, 800},
        {"arc", [&](InstancedShapes& b) {
             b.add_arc(64.25f, 64.25f, 40.0f, 40.0f, 10.0f, 0.0f, 3.6f, white);
         }, 300},
        {"polygon", [&](InstancedShapes& b) {
             AaPoint pts[5] = {{64, 14}, {110, 44}, {94, 100}, {34, 100}, {18, 44}};
             b.add_polygon(pts, white);
         }, 2500},
        {"triangle", [&](InstancedShapes& b) {
             AaPoint a{64, 16}, bb{112, 108}, c{16, 108};
             b.add_triangle(a, bb, c, white);
         }, 2500},
    };
    for (const ShapeCase& sc : cases) {
        const auto px = render_scene(sc.add);
        const int lit = lit_count(px);
        if (lit < sc.min_lit) {
            std::printf("FAIL: shape %s rendered %d lit pixels (< %d)\n", sc.name, lit,
                        sc.min_lit);
            ++g_failures;
        }
        check(lum(px, W, 1, 1) == 0, "shape keeps the padded quad exterior clear");
    }

    // Partial arc is smaller than the full ring.
    std::vector<uint8_t> full_arc = render_scene([&](InstancedShapes& b) {
        b.add_arc(64.25f, 64.25f, 40.0f, 40.0f, 10.0f, 0.0f, 6.2831853f, white);
    });
    std::vector<uint8_t> partial_arc = render_scene([&](InstancedShapes& b) {
        b.add_arc(64.25f, 64.25f, 40.0f, 40.0f, 10.0f, 0.0f, 3.14159f, white);
    });
    check(lit_count(full_arc) > lit_count(partial_arc) * 3 / 2,
          "partial arc paints less than the full ring");

    // Linear gradient + translucent opacity.
    std::vector<uint8_t> grad = render_scene([&](InstancedShapes& b) {
        AaShapeOptions o;
        o.gradient = AaGradient::Linear;
        o.grad_x0 = 24.0f;
        o.grad_y0 = 64.0f;
        o.grad_x1 = 104.0f;
        o.grad_y1 = 64.0f;
        o.color_to = AaColor::rgba(0.0f, 0.0f, 1.0f, 1.0f);
        b.add_round_rect(24.0f, 30.0f, 80.0f, 68.0f, 8.0f,
                         AaColor::rgba(1.0f, 0.0f, 0.0f, 1.0f), o);
    });
    const int rl = lum(grad, W, 30, 64, 0), bl = lum(grad, W, 30, 64, 2);
    const int rr = lum(grad, W, 98, 64, 0), br = lum(grad, W, 98, 64, 2);
    check(rl > bl && br > rr, "linear gradient interpolates per instance");
    check(intermediate_count(grad) > 4, "gradient shape keeps analytic AA edges");

    // Per-instance clip rect.
    std::vector<uint8_t> clipped = render_scene([&](InstancedShapes& b) {
        b.add_round_rect(20.0f, 20.0f, 88.0f, 88.0f, 10.0f, white);
        b.set_last_clip(0.0f, 0.0f, 64.0f, 128.0f);
    });
    check(lum(clipped, W, 40, 64) > 200 && lum(clipped, W, 100, 64) == 0,
          "per-instance clip removes the clipped half");

    // Steady-state: clear/re-add/upload does not reallocate list or grow GPU
    // buffers, and draw reports stable stats.
    {
        OffscreenTarget target =
            device->create_offscreen_target(W, H, TextureFormat::RGBA8Unorm, false);
        InstancedShapes batch(*device, 64, TextureFormat::RGBA8Unorm);
        batch.set_resolution(float(W), float(H));
        batch.reserve(64);
        const AaGpuInstance* first_data = nullptr;
        uint64_t grows = 0;
        std::string err;
        for (int frame = 0; frame < 6; ++frame) {
            batch.clear();
            batch.add_ellipse(64.25f, 64.25f, 30.0f, 30.0f, white);
            batch.add_capsule(10, 10, 110, 110, 4.0f, white);
            if (frame == 0) {
                first_data = batch.instances().data();
                check(batch.upload(&err), "steady-state upload");
                grows = batch.stats().buffer_grows;
            } else {
                check(batch.upload(&err), "steady-state upload after clear");
                check(batch.stats().buffer_grows == grows,
                      "no GPU buffer growth in steady state");
                check(batch.instances().data() == first_data,
                      "CPU instance vector pointer stays stable after clear");
            }
            auto enc = device->create_command_encoder();
            RenderPassDesc rp;
            rp.color_load = LoadOp::Clear;
            rp.clear = {0, 0, 0, 1};
            RenderPass pass = enc->begin_render_pass(target, rp);
            batch.draw(pass);
            pass.end();
            device->submit(*enc);
        }
        check(batch.stats().uploads == 6 && batch.stats().draws == 6 &&
                  batch.stats().pipeline_ready && batch.stats().buffer_grows == 0,
              "batch stats reflect cached pipeline/buffer reuse");
    }

    // Small storage limit rejects oversized uploads with a clear message.
    {
        GpuLimits small;
        small.max_storage_buffer_binding_size = 1024;
        std::string small_err;
        auto small_dev = Device::create_headless(small, &small_err);
        if (small_dev && small_dev->valid()) {
            InstancedShapes tiny(*small_dev, 1, TextureFormat::RGBA8Unorm);
            check(tiny.valid(), "tiny-limit batch initializes");
            for (int i = 0; i < 8; ++i)
                tiny.add_round_rect(float(i * 4), 0, 8, 8, 1, white);
            std::string err;
            check(!tiny.upload(&err), "upload above storage limit fails");
            check(err.find("storage") != std::string::npos,
                  "storage limit error names storage limit");
        }
    }

    // ── Canvas2D integration through the real renderer ─────────────────────
    {
        Frame frame;
        frame.begin(128.0f, 64.0f, 1);
        bamboo::detail::set_frame(&frame);
        auto canvas = std::make_shared<canvas::Canvas2D>();
        canvas->set_fill(rgb(0xffffff));
        canvas->fill_circle(44.25f, 32.25f, 20.0f);
        canvas->set_stroke(rgb(0x66ccff));
        canvas->set_line_width(4.0f);
        canvas->draw_line(70.25f, 10.25f, 116.25f, 52.25f);
        canvas::CanvasProps cp;
        cp.canvas = canvas;
        cp.width = 128.0f;
        cp.height = 64.0f;
        Element el = canvas::build(cp);
        frame.append(frame.root(), el.id());
        layout::compute(frame, frame.root(), 128.0f, 64.0f, 1.0f);

        render::Renderer renderer;
        const bool renderer_ok = renderer.init(
            bridge::device(*device), bridge::queue(*device),
            wgpu::TextureFormat::RGBA8Unorm);
        if (renderer_ok) {
            OffscreenTarget target =
                device->create_offscreen_target(128, 64, TextureFormat::RGBA8Unorm, false);
            renderer.render(frame, Theme::dark(), bridge::view(target.color_view()),
                            bridge::texture(target.color_texture()), 1.0f, 0.0, false);
            const auto px = device->read_pixels(target.color_texture());
            check(lum(px, 128, 44, 32) > 200, "Canvas2D circle rendered through AA batch");
            check(lum(px, 128, 5, 5) < 120, "Canvas2D background stays dark");
            const int canvas_mid = intermediate_count(px);
            check(canvas_mid >= 6,
                  "Canvas2D shapes have fractional analytic-AA coverage");
            check(lum(px, 128, 93, 31, 1) > 80 || lum(px, 128, 93, 31, 2) > 80,
                  "Canvas2D line rendered as AA capsule");
        } else {
            std::printf("SKIP Canvas2D renderer integration (renderer init failed)\n");
        }
        bamboo::detail::set_frame(nullptr);
    }

    if (g_failures == 0) {
        std::printf("instanced AA tests: all checks passed\n");
        return 0;
    }
    std::printf("instanced AA tests: %d failure(s)\n", g_failures);
    return 1;
}
