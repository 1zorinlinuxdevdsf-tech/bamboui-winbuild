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

// Canvas2D tests: imperative state, transforms, clip, paths (flattening
// quadratics/cubics/arcs), primitives, gradients, text/images, animation
// callback cadence, declarative presets and component integration.

#include <bamboo/canvas/Canvas2D.hpp>
#include <bamboo/canvas/CanvasPreset.hpp>
#include <bamboo/components/canvas/CanvasApi.hpp>
#include <bamboo/core/frame.hpp>

#include <cmath>
#include <cstdio>
#include <string>

namespace {
int g_failures = 0;
void check(bool ok, const char* what) {
    if (!ok) {
        ++g_failures;
        std::printf("FAIL: %s\n", what);
    }
}
bool near(float a, float b, float eps = 1e-3f) { return std::fabs(a - b) <= eps; }
} // namespace

int main() {
    bamboo::Frame test_frame;
    test_frame.begin(1280.0f, 800.0f, 1);
    bamboo::detail::set_frame(&test_frame);
    using namespace bamboo;
    using namespace bamboo::canvas;

    // ── Immediate primitives + style ───────────────────────────────────────
    Canvas2D c;
    c.set_fill(rgb(0xff0000));
    c.set_stroke(rgb(0x00ff00));
    c.set_line_width(3.0f);
    c.set_global_alpha(0.5f);
    c.fill_rect(10, 20, 30, 40);
    c.fill_round_rect(50, 20, 30, 40, 6);
    c.fill_circle(100, 100, 15);
    c.fill_ellipse(150, 100, 20, 10);
    c.draw_line(0, 0, 50, 50);
    c.stroke_rect(10, 70, 50, 30);
    check(c.primitives().size() == 6, "six immediate primitives recorded");
    if (c.primitives().size() == 6) {
        check(c.primitives()[0].kind == PrimitiveKind::Rect, "rect primitive kind");
        check(near(c.primitives()[0].rect.x, 10) && near(c.primitives()[0].rect.w, 30),
              "rect geometry");
        check(near(c.primitives()[0].opacity, 0.5f), "global alpha recorded");
        check(c.primitives()[1].kind == PrimitiveKind::RoundRect &&
                  near(c.primitives()[1].radius, 6),
              "rounded rect radius");
        check(c.primitives()[2].kind == PrimitiveKind::Ellipse, "circle maps to ellipse");
        check(c.primitives()[3].kind == PrimitiveKind::Ellipse &&
                  near(c.primitives()[3].rect.w, 40) && near(c.primitives()[3].rect.h, 20),
              "ellipse bounds");
        check(c.primitives()[4].kind == PrimitiveKind::Line &&
                  near(c.primitives()[4].stroke_width, 3.0f),
              "line primitive keeps the current line width");
        check(c.primitives()[5].kind == PrimitiveKind::Rect &&
                  c.primitives()[5].has_stroke && !c.primitives()[5].has_fill,
              "stroke rect is a border SDF instance");
    }

    // ── Transform + save/restore + clip ────────────────────────────────────
    Canvas2D t;
    t.save();
    t.translate(10, 5);
    t.scale(2, 2);
    t.set_fill(rgb(0xffffff));
    t.fill_rect(0, 0, 10, 10);
    check(t.primitives().size() == 1 && near(t.primitives()[0].rect.x, 10) &&
              near(t.primitives()[0].rect.y, 5) && near(t.primitives()[0].rect.w, 20),
          "translate+scale transform rect");
    t.restore();
    t.fill_rect(0, 0, 10, 10);
    check(t.primitives().size() == 2 && near(t.primitives()[1].rect.x, 0) &&
              near(t.primitives()[1].rect.w, 10),
          "restore resets transform");

    Canvas2D clip;
    clip.set_fill(rgb(0xffffff));
    clip.set_clip_rect(10, 10, 100, 100);
    clip.set_clip_rect(50, 50, 100, 100);
    clip.fill_rect(0, 0, 200, 200);
    check(clip.primitives().size() == 1 && clip.primitives()[0].has_clip &&
              near(clip.primitives()[0].clip.x, 50) &&
              near(clip.primitives()[0].clip.w, 60),
          "clip rects intersect");
    clip.reset_clip();
    clip.fill_rect(0, 0, 5, 5);
    check(clip.primitives().size() == 2 && !clip.primitives()[1].has_clip,
          "reset clip removes primitive clip");

    // Rotated rect turns into a polygon primitive (vector tessellation path).
    Canvas2D rot;
    rot.rotate(0.5f);
    rot.fill_rect(-10, -10, 20, 20);
    check(rot.primitives().size() == 1 &&
              rot.primitives()[0].kind == PrimitiveKind::Polygon &&
              rot.primitives()[0].points.size() == 4,
          "rotated rect flattened to polygon");

    // ── Paths: curves flatten, fill/stroke emit primitives ────────────────
    Canvas2D path;
    path.set_fill(rgb(0x00ff00));
    path.set_stroke(rgb(0x0000ff));
    path.set_line_width(2.0f);
    path.begin_path();
    path.move_to(0, 0);
    path.quadratic_to(20, 40, 40, 0);
    path.cubic_to(50, -20, 60, 20, 70, 0);
    path.line_to(70, 40);
    path.close_path();
    path.fill();
    path.stroke();
    check(path.primitives().size() == 2, "path fill and stroke emit two primitives");
    if (path.primitives().size() == 2) {
        check(path.primitives()[0].kind == PrimitiveKind::Polygon &&
                  path.primitives()[0].points.size() > 20,
              "quadratic/cubic curves flatten into polygon points");
        check(path.primitives()[1].kind == PrimitiveKind::Polyline &&
                  path.primitives()[1].closed,
              "stroke emits closed polyline");
    }
    path.begin_path();
    path.arc(100, 100, 20, 0.0f, 6.2831853f, false);
    path.fill();
    check(path.primitives().size() == 3 && path.primitives()[2].points.size() >= 32,
          "arc flattens into polyline");

    // ── Gradients ──────────────────────────────────────────────────────────
    Paint linear = Paint::linear(0, 0, 100, 0, {{0.0f, rgb(0x000000)}, {1.0f, rgb(0xffffff)}});
    Color mid = Canvas2D::sample_paint(linear, 50, 10);
    check(mid.r > 100 && mid.r < 155, "linear gradient samples midpoint");
    Color start = Canvas2D::sample_paint(linear, -20, 10);
    check(start.r == 0, "linear gradient clamps before start");
    Paint radial = Paint::radial(50, 50, 50, {{0.0f, rgb(0xffffff)}, {1.0f, rgb(0x000000)}});
    Color rmid = Canvas2D::sample_paint(radial, 50, 50);
    check(rmid.r > 240, "radial gradient center is first stop");
    Canvas2D grad_canvas;
    grad_canvas.set_fill_radial(30, 30, 40, {{0.0f, rgb(0xff0000)}, {1.0f, rgb(0x0000ff)}});
    grad_canvas.fill_circle(30, 30, 40);
    check(grad_canvas.primitives().size() == 1 &&
              grad_canvas.primitives()[0].fill.kind == PaintKind::RadialGradient,
          "radial gradient paint recorded");

    // ── Text + image primitives ────────────────────────────────────────────
    Canvas2D text_canvas;
    text_canvas.set_font(18, true);
    text_canvas.set_fill(rgb(0xffffff));
    text_canvas.set_text_align(CanvasTextAlign::Center);
    text_canvas.fill_text("Hello Canvas", 100, 50);
    check(text_canvas.primitives().size() == 1 &&
              text_canvas.primitives()[0].kind == PrimitiveKind::Text &&
              text_canvas.primitives()[0].text == "Hello Canvas" &&
              near(text_canvas.primitives()[0].font_size, 18) &&
              text_canvas.primitives()[0].bold &&
              text_canvas.primitives()[0].text_align == CanvasTextAlign::Center,
          "text primitive records text, font size, weight and align");
    Canvas2D img_canvas;
    img_canvas.draw_image("assets/images/bamboo-garden.png", 10, 10, 100, 60);
    check(img_canvas.primitives().size() == 1 &&
              img_canvas.primitives()[0].kind == PrimitiveKind::Image &&
              near(img_canvas.primitives()[0].image_dst.w, 100),
          "image primitive records destination");

    // ── Revision, paint_hz animation callback, static signature ───────────
    Canvas2D anim;
    check(!anim.animated(), "static canvas is not animated");
    const uint64_t r0 = anim.revision();
    anim.request_redraw();
    check(anim.revision() == r0 + 1, "request_redraw bumps revision");
    int calls = 0;
    anim.set_paint_hz(30.0f);
    anim.set_animation_callback([&](Canvas2D& canvas, double time) {
        ++calls;
        canvas.clear();
        canvas.set_fill(rgb(0xffffff));
        canvas.fill_circle(float(20 + time * 10.0), 20, 10);
    });
    check(anim.animated(), "paint_hz + callback marks canvas animated");
    const uint64_t s0 = anim.content_signature(1.0);
    anim.prepare(1.0 / 30.0);
    anim.prepare(1.0 / 30.0);
    check(calls == 1, "prepare invokes callback once per tick");
    const uint64_t s1 = anim.content_signature(1.0 / 30.0);
    anim.prepare(2.0 / 30.0);
    check(calls == 2, "next tick invokes callback again");
    check(s0 != anim.content_signature(2.0 / 30.0) || s1 != s0,
          "animated signature changes with tick");
    anim.set_paused(true);
    check(!anim.animated(), "paused canvas stops animating");

    // ── Declarative presets + component ────────────────────────────────────
    CanvasPresetLibrary& lib = library();
    lib.load();
    check(lib.size() >= 1, "at least one canvas preset is embedded");
    const CanvasPreset* rings = lib.find("rings");
    check(rings != nullptr, "rings preset exists");
    if (rings) {
        Canvas2D preset_canvas;
        std::string error;
        check(apply_preset(preset_canvas, rings->json, &error),
              "preset command list applies");
        check(preset_canvas.primitives().size() >= 4, "preset recorded expected primitives");
    }
    std::string error;
    Canvas2D bad_canvas;
    check(!apply_preset(bad_canvas, R"({"commands":[{"op":"bogus"}]})", &error),
          "unknown preset op rejected");
    check(error.find("bogus") != std::string::npos, "preset error names the op");

    auto shared = std::make_shared<Canvas2D>();
    shared->set_fill(rgb(0xffffff));
    shared->fill_rect(0, 0, 50, 50);
    CanvasProps cp;
    cp.canvas = shared;
    cp.width = 200.0f;
    cp.height = 100.0f;
    cp.radius = 8.0f;
    cp.opacity = 0.8f;
    Element el = build(cp);
    check(el.valid(), "canvas component build returns element");
    const Node& node = detail::frame().node(el.id());
    check(node.style.width.value == 200.0f && node.style.height.value == 100.0f &&
              near(node.style.radius.tl, 8.0f) && near(node.style.opacity, 0.8f),
          "canvas element applies Style from props");
    check(node.custom_paint && node.custom_paint->kind() == CustomPaintKind::Canvas2D,
          "Canvas2D source attached to node");

    if (g_failures == 0) {
        std::printf("canvas tests: all checks passed\n");
        return 0;
    }
    std::printf("canvas tests: %d failure(s)\n", g_failures);
    bamboo::detail::set_frame(nullptr);
    return 1;
}
