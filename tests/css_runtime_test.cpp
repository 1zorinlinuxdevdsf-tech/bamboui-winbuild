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

// CSS phase-2 runtime tests: layout channels + incremental relayout, auto
// width/height (interpolate-size), FLIP layout transitions, general style
// transitions, lifecycle events with a fake clock, scroll-driven timelines,
// filter chains, clip-path, animated gradients and 3D transforms.

#include <bamboo/anim/CssEffect.hpp>
#include <bamboo/anim/CssEvents.hpp>
#include <bamboo/anim/CssLayout.hpp>
#include <bamboo/anim/CssProperties.hpp>
#include <bamboo/anim/CssTimeline.hpp>
#include <bamboo/anim/CssTransitionRuntime.hpp>
#include <bamboo/anim/Flip.hpp>
#include <bamboo/anim/Timing.hpp>
#include <bamboo/anim/anim.hpp>
#include <bamboo/bamboo.hpp>
#include <bamboo/core/frame.hpp>
#include <bamboo/ui/layout.hpp>
#include <bamboo/ui/paint_visibility.hpp>
#include "render/dynamic_tracker.hpp"

#include <cmath>
#include <cstdio>
#include <memory>
#include <span>
#include <string>
#include <vector>

using namespace bamboo;

namespace {
int g_failures = 0;
void check(bool ok, const char* what) {
    if (!ok) {
        ++g_failures;
        std::printf("FAIL: %s\\n", what);
    }
}
bool near(float a, float b, float eps = 0.05f) { return std::fabs(a - b) <= eps; }
void check_near(float a, float b, const char* what, float eps = 0.05f) {
    if (!near(a, b, eps)) {
        ++g_failures;
        std::printf("FAIL: %s (got %.3f expected %.3f)\\n", what, a, b);
    }
}

struct Scene {
    Frame frame;
    explicit Scene(float w = 400.0f, float h = 300.0f) {
        frame.begin(w, h, 1);
        detail::set_frame(&frame);
        Element root(frame.root());
        root.flex_col();
    }
    ~Scene() { detail::set_frame(nullptr); }
    Element root() { return Element(frame.root()); }
    Rect rect(const Element& e) const { return frame.node(e.id()).rect; }
    void compute(float w = 400.0f, float h = 300.0f) {
        layout::compute(frame, frame.root(), w, h, 1.0f);
    }
};

std::shared_ptr<const anim::CssAnimationData> parse_css(const std::string& body) {
    std::string error;
    auto clip = anim::parse_clip(body, &error);
    if (!clip || !clip->css) {
        std::printf("FAIL: parse clip: %s\\n", error.c_str());
        ++g_failures;
        return nullptr;
    }
    return clip->css;
}

std::string clip_json(const std::string& from, const std::string& to,
                      const std::string& anim_extra = "\"timing_function\": \"linear\", \"fill_mode\": \"both\"") {
    return "{\"schema\":2,\"id\":\"test/css/probe\",\"scope\":\"test\",\"target\":\"*\","
           "\"role\":\"css\",\"trigger\":\"manual\",\"description\":\"probe\","
           "\"keyframes\":{\"from\":" + from + ",\"to\":" + to + "},"
           "\"animation\":{\"duration_ms\":1000," + anim_extra + "}}";
}

// Applies one layer's layout channels to a node and relayouts its subtree
// incrementally (mirrors what the host does per frame).
void apply_layout(Frame& frame, NodeId id, const anim::CssAnimationData* data, double local_ms,
                  bool* first = nullptr) {
    Node& node = frame.node(id);
    if (!node.css_layout_base.valid) {
        node.css_layout_base = anim::capture_css_layout_base(node);
        if (first) *first = true;
    }
    Style base = node.style;
    anim::restore_css_layout_base(base, node.css_layout_base);
    anim::CssLayer layer;
    layer.animation = data;
    layer.local_time_ms = local_ms;
    anim::CssLengthContext ctx = anim::css_length_context_for_node(frame, id);
    ctx.auto_w = node.css_layout_base.auto_w;
    ctx.auto_h = node.css_layout_base.auto_h;
    const anim::CssLayoutSampleResult res =
        anim::sample_css_layout_layers(std::span<const anim::CssLayer>(&layer, 1), base, ctx,
                                       ctx.reference_w, ctx.reference_h);
    anim::copy_css_layout_properties(node.style, res.style);
    node.layout_dirty = true;
    layout::relayout_dirty(frame, frame.root(), 1.0f);
}

void test_layout_properties() {
    {
        Scene s;
        Element root = s.root();
        root.flex_row().w(px(300.0f)).h(px(100.0f)).gap(10.0f);
        Element a = div().w(px(40.0f)).h(px(40.0f));
        Element b = div().w(px(60.0f)).h(px(40.0f));
        root.child(a).child(b);
        s.compute(300.0f, 100.0f);
        const NodeId aid = a.id();
        const uint32_t b_calls = s.frame.node(b.id()).measure_calls;
        auto data = parse_css(clip_json("{\"width\":\"40px\"}", "{\"width\":\"120px\"}"));
        if (data) {
            apply_layout(s.frame, aid, data.get(), 0.0);
            check_near(s.rect(a).w, 40.0f, "layout width t=0");
            apply_layout(s.frame, aid, data.get(), 500.0);
            check_near(s.rect(a).w, 80.0f, "layout width t=500");
            apply_layout(s.frame, aid, data.get(), 1000.0);
            check_near(s.rect(a).w, 120.0f, "layout width t=1000");
            check(s.frame.node(b.id()).measure_calls == b_calls,
                  "layout width: sibling not re-measured");
            check(s.frame.node(aid).rect.x == 0.0f, "layout width keeps origin");
        }
    }
    {
        Scene s;
        Element root = s.root();
        root.flex_row().w(px(300.0f)).h(px(100.0f));
        Element a = div().w(px(60.0f)).h(px(20.0f)).m(0.0f);
        root.child(a);
        s.compute(300.0f, 100.0f);
        auto height = parse_css(clip_json("{\"height\":\"20px\"}", "{\"height\":\"60px\"}"));
        if (height) {
            apply_layout(s.frame, a.id(), height.get(), 500.0);
            check_near(s.rect(a).h, 40.0f, "layout height t=500");
        }
        auto margin = parse_css(clip_json("{\"margin-left\":\"0px\"}", "{\"margin-left\":\"20px\"}"));
        if (margin) {
            s.frame.node(a.id()).style.margin.left = 0.0f;
            apply_layout(s.frame, a.id(), margin.get(), 500.0);
            check_near(s.rect(a).x, 10.0f, "layout margin-left t=500");
        }
    }
    {
        Scene s;
        Element root = s.root();
        root.flex_row().w(px(300.0f)).h(px(100.0f));
        Element p = div().flex_row().w(px(200.0f)).h(px(80.0f)).gap(0.0f);
        Element c1 = div().w(px(30.0f)).h(px(20.0f));
        Element c2 = div().w(px(30.0f)).h(px(20.0f));
        p.child(c1).child(c2);
        Element other = div().w(px(50.0f)).h(px(20.0f));
        root.child(p).child(other);
        s.compute(300.0f, 100.0f);
        const uint32_t other_calls = s.frame.node(other.id()).measure_calls;
        auto gap = parse_css(clip_json("{\"gap\":\"0px\"}", "{\"gap\":\"20px\"}"));
        if (gap) {
            apply_layout(s.frame, p.id(), gap.get(), 500.0);
            check_near(s.rect(c2).x - (s.rect(c1).x + s.rect(c1).w), 10.0f,
                       "layout gap t=500 adds half spacing");
            check(s.frame.node(other.id()).measure_calls == other_calls,
                  "layout gap: outside sibling not re-measured");
        }
        auto pad = parse_css(clip_json("{\"padding-left\":\"0px\"}", "{\"padding-left\":\"16px\"}"));
        if (pad) {
            apply_layout(s.frame, p.id(), pad.get(), 500.0);
            check_near(s.rect(c1).x - s.rect(p).x, 8.0f, "layout padding-left t=500");
        }
        auto inset = parse_css(clip_json("{\"left\":\"0px\"}", "{\"left\":\"24px\"}"));
        if (inset) {
            s.frame.node(p.id()).style.position = PositionMode::Relative;
            apply_layout(s.frame, p.id(), inset.get(), 500.0);
            check_near(s.rect(p).x, 12.0f, "layout inset left t=500");
        }
        auto basis = parse_css(clip_json("{\"flex-basis\":\"30px\"}", "{\"flex-basis\":\"90px\"}"));
        if (basis) {
            // Child inside the fixed-size container; mark the parent dirty.
            const NodeId cid = c1.id();
            s.frame.node(cid).style.flex_basis = px(30.0f);
            s.frame.node(cid).css_layout_base = anim::capture_css_layout_base(s.frame.node(cid));
            const uint32_t other2 = s.frame.node(other.id()).measure_calls;
            Style base = s.frame.node(cid).style;
            anim::restore_css_layout_base(base, s.frame.node(cid).css_layout_base);
            anim::CssLayer layer{basis.get(), 500.0, false, nullptr};
            anim::CssLengthContext ctx = anim::css_length_context_for_node(s.frame, cid);
            auto res = anim::sample_css_layout_layers(std::span<const anim::CssLayer>(&layer, 1),
                                                      base, ctx, 200.0f, 80.0f);
            anim::copy_css_layout_properties(s.frame.node(cid).style, res.style);
            s.frame.node(p.id()).layout_dirty = true;
            layout::relayout_dirty(s.frame, s.frame.root(), 1.0f);
            check_near(s.rect(c1).w, 60.0f, "layout flex-basis t=500");
            check(s.frame.node(other.id()).measure_calls == other2,
                  "layout flex-basis: outside sibling not re-measured");
        }
        auto grow = parse_css(clip_json("{\"flex-grow\":0}", "{\"flex-grow\":1}"));
        if (grow) {
            // Fixed row with one grow item filling the parent.
            s.frame.node(c1.id()).style.flex_basis = px(0.0f);
            s.frame.node(c1.id()).css_layout_base = anim::capture_css_layout_base(s.frame.node(c1.id()));
            s.frame.node(c1.id()).style.grow = 0.0f;
            anim::CssLayer layer{grow.get(), 1000.0, false, nullptr};
            anim::CssLengthContext ctx = anim::css_length_context_for_node(s.frame, c1.id());
            Style base = s.frame.node(c1.id()).style;
            anim::restore_css_layout_base(base, s.frame.node(c1.id()).css_layout_base);
            auto res = anim::sample_css_layout_layers(std::span<const anim::CssLayer>(&layer, 1),
                                                      base, ctx, 200.0f, 80.0f);
            anim::copy_css_layout_properties(s.frame.node(c1.id()).style, res.style);
            check_near(s.frame.node(c1.id()).style.grow, 1.0f, "layout flex-grow t=1000");
            s.frame.node(p.id()).layout_dirty = true;
            layout::relayout_dirty(s.frame, s.frame.root(), 1.0f);
            check(s.rect(c1).w > 30.0f, "layout flex-grow increases width");
        }
    }
    {
        Scene s;
        Element root = s.root();
        root.flex_col().w(px(300.0f)).h(px(200.0f));
        Element t = text("Layout font size animation sample text");
        t.w(px(200.0f));
        root.child(t);
        s.compute(300.0f, 200.0f);
        const float base_h = s.rect(t).h;
        auto fsize = parse_css(clip_json("{\"font-size\":\"12px\"}", "{\"font-size\":\"24px\"}"));
        if (fsize) {
            apply_layout(s.frame, t.id(), fsize.get(), 1000.0);
            check(s.rect(t).h > base_h + 4.0f, "layout font-size changes text height");
        }
    }
    {
        // fill:none restores the base style after the animation ends.
        Scene s;
        Element root = s.root();
        root.flex_row().w(px(300.0f)).h(px(100.0f));
        Element a = div().w(px(40.0f)).h(px(40.0f));
        root.child(a);
        s.compute(300.0f, 100.0f);
        auto data = parse_css(clip_json(
            "{\"width\":\"40px\"}", "{\"width\":\"120px\"}",
            "\"timing_function\":\"linear\", \"fill_mode\":\"none\""));
        if (data) {
            apply_layout(s.frame, a.id(), data.get(), 500.0);
            check_near(s.rect(a).w, 80.0f, "fill none mid");
            apply_layout(s.frame, a.id(), data.get(), 1500.0);
            check_near(s.rect(a).w, 40.0f, "fill none restores base");
        }
    }
}

void test_percent_self_relayout() {
    Scene s;
    Element root = s.root();
    root.flex_row().w(px(400.0f)).h(px(200.0f));
    Element stage = div().flex().items_center().justify_center().w(px(300.0f)).h(px(100.0f)).border(1.0f, Color{80, 80, 80, 255}).clip();
    Element layer = div().flex().items_center().justify_center().w(pct(100.0f)).h(pct(100.0f))
                          .gap(0.0f).p(8.0f).bg(Color{80, 80, 80, 255});
    Element mount = div().flex().items_center().justify_center().w(pct(100.0f)).h(pct(100.0f)).p(8.0f);
    Element panel = div().w(px(150.0f)).h(px(40.0f)).bg(Color{120, 120, 120, 255});
    mount.child(panel);
    layer.child(mount);
    stage.child(layer);
    root.child(stage);
    s.compute(400.0f, 200.0f);
    const Rect base = s.rect(layer);
    check(base.w > 250.0f && base.h > 80.0f, "percent layer base rect");
    auto gap = parse_css(clip_json("{\"gap\":\"0px\"}", "{\"gap\":\"20px\"}"));
    if (gap) {
        apply_layout(s.frame, layer.id(), gap.get(), 500.0);
        check(s.rect(layer).w > 250.0f && s.rect(layer).h > 80.0f,
              "percent layer keeps size when gap animates");
    }
    auto width = parse_css(clip_json("{\"width\":\"60px\"}", "{\"width\":\"120px\"}"));
    if (width) {
        apply_layout(s.frame, layer.id(), width.get(), 500.0);
        check_near(s.rect(layer).w, 90.0f, "percent layer animated width px");
    }
}
void test_paint_visibility_and_dynamic_tracker() {
    Scene s;
    Element root = s.root();
    root.w(px(400.0f)).h(px(300.0f));
    Element clipped = div().w(px(120.0f)).h(px(120.0f)).shrink(0.0f).clip();
    Element inside = div().w(px(40.0f)).h(px(40.0f));
    Element outside = div().w(px(40.0f)).h(px(40.0f));
    outside.style().margin.top = 500.0f;
    Element clipped_out = div().w(px(40.0f)).h(px(40.0f));
    clipped_out.style().position = PositionMode::Absolute;
    clipped_out.style().left = 200.0f;
    clipped_out.style().top = 10.0f;
    clipped.child(inside).child(clipped_out);
    root.child(clipped).child(outside);
    s.compute(400.0f, 300.0f);
    check(paint::node_paint_visible(s.frame, inside.id()), "visibility: inside viewport");
    check(!paint::node_paint_visible(s.frame, outside.id()),
          "visibility: below viewport is hidden");
    check(!paint::node_paint_visible(s.frame, clipped_out.id()),
          "visibility: clipped by ancestor is hidden");

    // Dynamic-texture tracker: static/off-screen textures do not force full
    // repaint; only a visible generation change or visible appearance does.
    Element dyn = div().w(px(60.0f)).h(px(60.0f));
    dyn.style().position = PositionMode::Absolute;
    dyn.style().left = 0.0f;
    dyn.style().top = 0.0f;
    root.child(dyn);
    s.compute(400.0f, 300.0f);
    Node& dn = s.frame.node(dyn.id());
    std::vector<uint8_t> pixels(4u * 4u * 4u, 0);
    dn.image_rgba = std::make_shared<const std::vector<uint8_t>>(pixels);
    dn.image_rgba_width = 4;
    dn.image_rgba_height = 4;
    dn.image_key = "test.dynamic";
    dn.image_generation = 1;
    std::vector<render::VisibleDynamicTexture> prev;
    std::vector<render::VisibleDynamicTexture> next;
    check(render::update_visible_dynamic(s.frame, prev, next),
          "dynamic tracker: visible appearance forces one full frame");
    check(!render::update_visible_dynamic(s.frame, prev, next),
          "dynamic tracker: static visible texture keeps partial");
    dn.image_generation = 2;
    check(render::update_visible_dynamic(s.frame, prev, next),
          "dynamic tracker: visible generation change forces full");
    check(!render::update_visible_dynamic(s.frame, prev, next),
          "dynamic tracker: settled generation keeps partial");
    dn.rect.y = 1000.0f;
    check(render::update_visible_dynamic(s.frame, prev, next),
          "dynamic tracker: visible disappearance forces full");
    check(!render::update_visible_dynamic(s.frame, prev, next),
          "dynamic tracker: hidden static texture keeps partial");
    dn.image_generation = 3;
    check(!render::update_visible_dynamic(s.frame, prev, next),
          "dynamic tracker: off-screen generation change keeps partial");
    dn.rect.y = 0.0f;
    check(render::update_visible_dynamic(s.frame, prev, next),
          "dynamic tracker: re-entering visible forces full");
}

void test_auto_keywords() {
    Scene s;
    Element root = s.root();
    root.flex_col().w(px(300.0f)).h(px(200.0f));
    Element card = div().flex_col().w(px(120.0f)).p(0.0f);
    Element child = div().w(px(80.0f)).h(px(30.0f));
    card.child(child);
    root.child(card);
    s.compute(300.0f, 200.0f);
    const float intrinsic_h = s.frame.node(card.id()).intrinsic_h;
    check_near(intrinsic_h, 30.0f, "auto: intrinsic height of card");
    auto data = parse_css(clip_json(
        "{\"height\":\"auto\"}", "{\"height\":\"90px\"}",
        "\"timing_function\":\"linear\", \"fill_mode\":\"both\", \"interpolate_size\": true"));
    if (data) {
        check(data->spec.allow_keywords, "auto: allow_keywords parsed");
        apply_layout(s.frame, card.id(), data.get(), 0.0);
        check_near(s.rect(card).h, 30.0f, "auto height t=0 uses intrinsic");
        apply_layout(s.frame, card.id(), data.get(), 500.0);
        check_near(s.rect(card).h, 60.0f, "auto height t=500 interpolates px->px");
        apply_layout(s.frame, card.id(), data.get(), 1000.0);
        check_near(s.rect(card).h, 90.0f, "auto height t=1000 lands on target");
        apply_layout(s.frame, card.id(), data.get(), 1500.0);
        check_near(s.rect(card).h, 90.0f, "auto height fill both holds target");
    }
    // width auto -> px
    Scene s2;
    Element root2 = s2.root();
    root2.flex_col().w(px(300.0f)).h(px(100.0f));
    Element box = div().w(px(70.0f)).h(px(20.0f));
    root2.child(box);
    s2.compute(300.0f, 100.0f);
    auto wdata = parse_css(clip_json(
        "{\"width\":\"auto\"}", "{\"width\":\"150px\"}",
        "\"timing_function\":\"linear\", \"fill_mode\":\"both\", \"interpolate_size\": true"));
    if (wdata) {
        s2.frame.node(box.id()).css_layout_base = anim::capture_css_layout_base(s2.frame.node(box.id()));
        // Force intrinsic width to the measured base (70) via captured base.
        apply_layout(s2.frame, box.id(), wdata.get(), 0.0);
        check_near(s2.rect(box).w, 70.0f, "auto width t=0");
        apply_layout(s2.frame, box.id(), wdata.get(), 500.0);
        check_near(s2.rect(box).w, 110.0f, "auto width t=500");
    }
}

void test_flip() {
    Scene s;
    Element root = s.root();
    root.flex_row().w(px(300.0f)).h(px(100.0f));
    Element a = div().w(px(60.0f)).h(px(40.0f)).layout_transition("a", 400.0);
    Element b = div().w(px(60.0f)).h(px(40.0f)).layout_transition("b", 200.0);
    root.child(a).child(b);
    s.compute(300.0f, 100.0f);
    const Rect old_a = s.rect(a);
    FlipTracker flip;
    flip.capture(s.frame);
    // Change layout: real rect changes immediately (full compute).
    s.frame.node(a.id()).style.width = px(160.0f);
    s.frame.node(b.id()).style.width = px(120.0f);
    s.frame.node(b.id()).layout_transition_key = "b"; // keep key
    s.frame.node(a.id()).layout_transition_key = "a";
    // New frame generation after rebuild keeps nodes for this unit test.
    layout::compute(s.frame, s.frame.root(), 300.0f, 100.0f, 1.0f);
    const Rect new_a = s.rect(a);
    check_near(new_a.w, 160.0f, "flip: layout rect is final immediately");
    check(flip.start(s.frame, 1000.0) == 2, "flip: starts both keyed nodes");
    const uint32_t calls = s.frame.node(a.id()).measure_calls;
    bool active = flip.advance(s.frame, 1100.0);
    check(active, "flip: active mid-run");
    check_near(s.rect(a).w, 160.0f, "flip: rect stays final mid-run");
    const Node& na = s.frame.node(a.id());
    check(std::fabs(na.style.anim_scale_x - 1.0f) > 0.05f ||
              std::fabs(na.style.anim_offset_x) > 0.5f,
          "flip: intermediate is a paint-only transform");
    // Effective transformed left edge must land on old rect.x.
    const float t = 0.25f; // 100/400 linear-ish ease? just check monotonic bounds
    (void)t;
    const float scaled_w = new_a.w * na.style.anim_scale_x;
    const float left = new_a.x + (new_a.w - scaled_w) * 0.5f + na.style.anim_offset_x;
    check(left >= old_a.x - 40.0f && left <= old_a.x + 40.0f,
          "flip: transform interpolates toward old rect");
    check(s.frame.node(a.id()).measure_calls == calls,
          "flip: no relayout while advancing");
    flip.advance(s.frame, 1401.0);
    check(s.frame.node(a.id()).flip_run == nullptr, "flip: settles and clears");
    check_near(s.frame.node(a.id()).style.anim_offset_x, 0.0f, "flip: final transform identity");
    check_near(s.frame.node(b.id()).style.anim_scale_x, 1.0f, "flip: second key settles");
}

void test_transitions_general() {
    anim::CssTransitionRuntime rt;
    Style from;
    from.opacity = 1.0f;
    from.bg = Color{0, 0, 0, 255};
    from.anim_offset_x = 0.0f;
    Style to = from;
    to.opacity = 0.0f;
    to.bg = Color{255, 0, 0, 255};
    to.anim_offset_x = 20.0f;
    std::string error;
    auto list = anim::parse_transition_shorthand(
        "opacity 200ms linear, background-color 400ms linear 100ms, transform 200ms linear", &error);
    check(list.has_value(), "transition specs parse");
    if (!list) return;
    auto shared = std::make_shared<const anim::TransitionList>(*list);
    std::vector<anim::CssEvent> events;
    const anim::CssEventSink sink = [&events](const anim::CssEvent& ev) { events.push_back(ev); };
    check(!rt.update("node", from, shared, 0.0, sink), "first target does not animate");
    Style out;
    rt.sample("node", out, 0.0, sink);
    check(rt.update("node", to, shared, 100.0, sink), "retarget starts transition");
    rt.sample("node", out, 100.0, sink);
    check_near(out.opacity, 1.0f, "general transition starts at from");
    bool active = rt.sample("node", out, 200.0, sink);
    check(active, "general transition active mid");
    check_near(out.opacity, 0.5f, "general transition opacity 100/200");
    check_near(out.anim_offset_x, 10.0f, "general transition transform mid");
    rt.sample("node", out, 700.0, sink);
    check_near(out.opacity, 0.0f, "general transition opacity end");
    check_near(out.bg.r, 255.0f, "general transition bg end");
    check_near(out.anim_offset_x, 20.0f, "general transition transform end");
    bool saw_run = false, saw_end = false;
    for (const auto& ev : events) {
        if (ev.type == anim::CssEventType::TransitionRun) saw_run = true;
        if (ev.type == anim::CssEventType::TransitionEnd) saw_end = true;
    }
    check(saw_run && saw_end, "transitionrun and transitionend emitted");
}

void test_events_fake_clock() {
    double fake = 10.0;
    Anim anim;
    anim.set_clock([&fake] { return fake; });
    anim.set_live(true);
    std::vector<anim::CssEvent> events;
    anim.set_event_callback([&events](const anim::CssEvent& ev) { events.push_back(ev); });
    anim.begin_build();
    AnimStep step = anim.play_css("events_test", "css", "global/css/fade_in_up", 0.0, nullptr,
                                  false, false);
    check(step.is_css(), "events: CSS clip loads");
    fake = 10.2;
    anim.sample(step.key());
    bool saw_start = false;
    for (const auto& ev : events)
        if (ev.type == anim::CssEventType::AnimationStart) {
            saw_start = true;
            check_near(float(ev.timestamp_ms), 10200.0f, "animationstart timestamp", 1.0f);
        }
    check(saw_start, "animationstart emitted");
    fake = 11.2;
    anim.sample(step.key());
    bool saw_end = false;
    for (const auto& ev : events)
        if (ev.type == anim::CssEventType::AnimationEnd) saw_end = true;
    check(saw_end, "animationend emitted");

    // Iteration + cancel with a looping clip.
    events.clear();
    anim.begin_build();
    const anim::Clip* clip = anim.clip("global/css/pulse_soft");
    const double dur = clip ? double(clip->css->spec.duration_ms) : 1200.0;
    fake = 20.0;
    AnimStep loop = anim.motion("events_test", "loop", "global/css/pulse_soft", true);
    anim.sample(loop.key());
    fake = 20.0 + (dur + 50.0) / 1000.0;
    anim.sample(loop.key());
    bool saw_iter = false;
    for (const auto& ev : events)
        if (ev.type == anim::CssEventType::AnimationIteration) saw_iter = true;
    check(saw_iter, "animationiteration emitted across loop");
    anim.set_target(loop.key(), 0.0f);
    bool saw_cancel = false;
    for (const auto& ev : events)
        if (ev.type == anim::CssEventType::AnimationCancel) saw_cancel = true;
    check(saw_cancel, "animationcancel emitted on target off");
}

void test_scroll_timelines() {
    std::string error;
    auto tl = anim::parse_animation_timeline("scroll(root inline)", &error);
    check(tl && tl->type == anim::TimelineType::Scroll &&
              tl->scroller == anim::ScrollScroller::Root &&
              tl->axis == anim::ScrollAxis::Inline,
          "timeline: scroll(root inline) parses");
    auto view = anim::parse_animation_timeline("view()", &error);
    check(view && view->type == anim::TimelineType::View, "timeline: view() parses");
    auto range = anim::parse_animation_range("10% 90%", &error);
    check(range && near(range->first, 0.1f) && near(range->second, 0.9f),
          "range: percentage range");
    auto named = anim::parse_animation_range("entry 0% exit 100%", &error);
    check(named.has_value(), "range: named range parses");

    std::string clip = R"json({
      "schema": 2, "id": "test/css/scroll_fade", "scope": "test", "target": "*",
      "role": "css", "trigger": "manual", "description": "scroll fade",
      "keyframes": { "from": { "opacity": 0 }, "to": { "opacity": 1 } },
      "animation": { "duration_ms": 1000, "timing_function": "linear",
                     "timeline": "scroll(nearest block)", "range": "0% 100%" }
    })json";
    auto data = parse_css(clip);
    check(data && data->spec.timeline.type == anim::TimelineType::Scroll,
          "scroll timeline JSON parses");
    Scene s;
    Element root = s.root();
    root.w(px(200.0f)).h(px(120.0f)).scroll_enabled(true);
    Element content = div().w(px(200.0f)).h(px(620.0f));
    Element item = div().w(px(100.0f)).h(px(40.0f)).m(0.0f);
    item.style().margin.top = 200.0f;
    content.child(item);
    root.child(content);
    s.compute(200.0f, 120.0f);
    const NodeId scroll_id = root.id();
    const NodeId item_id = item.id();
    const float max_scroll = s.frame.node(scroll_id).scroll_max;
    check(max_scroll > 300.0f, "scroll timeline: content overflows viewport");
    layout::set_scroll_offset(s.frame, scroll_id, max_scroll * 0.5f);
    float progress = -1.0f;
    if (data) {
        check(anim::resolve_css_timeline_progress(s.frame, item_id, data->spec.timeline,
                                                  data->spec.range_start, data->spec.range_end,
                                                  &progress),
              "scroll timeline resolves from frame state");
        check_near(progress, 0.5f, "scroll timeline progress follows scroll offset", 0.02f);
        anim::CssLayer layer;
        layer.animation = data.get();
        layer.timeline_driven = true;
        layer.timeline_progress = progress;
        Style base;
        const anim::CssTimelineResult res =
            anim::apply_css_layers(std::span<const anim::CssLayer>(&layer, 1), base);
        check_near(res.style.opacity, 0.5f, "scroll timeline samples keyframes at progress");
        layout::set_scroll_offset(s.frame, scroll_id, max_scroll);
        anim::resolve_css_timeline_progress(s.frame, item_id, data->spec.timeline, 0.0f, 1.0f,
                                            &progress);
        check_near(progress, 1.0f, "scroll timeline at bottom is 1", 0.02f);
        layout::set_scroll_offset(s.frame, scroll_id, 0.0f);
        anim::resolve_css_timeline_progress(s.frame, item_id, data->spec.timeline, 0.0f, 1.0f,
                                            &progress);
        check_near(progress, 0.0f, "scroll timeline at top is 0", 0.02f);
    }
    anim::TimelineSpec view_spec;
    view_spec.type = anim::TimelineType::View;
    layout::set_scroll_offset(s.frame, scroll_id, 100.0f);
    float view_progress = -1.0f;
    check(anim::resolve_css_timeline_progress(s.frame, item_id, view_spec, 0.0f, 1.0f,
                                              &view_progress),
          "view timeline resolves from target rect");
    check(view_progress >= 0.0f && view_progress <= 1.0f, "view timeline progress clamped");
}

void test_new_value_parsing() {
    std::string error;
    std::vector<std::string> warnings;
    auto filter = anim::parse_css_value(
        anim::CssProperty::Filter,
        "blur(4px) brightness(1.5) contrast(80%) saturate(1.2) grayscale(0.5) sepia(0.2) hue-rotate(90deg) invert(0.1) opacity(0.8) drop-shadow(2px 4px 3px #000)",
        &error, &warnings);
    check(filter && filter->kind == anim::CssValueKind::Filter, "filter chain parses");
    if (filter) {
        check(filter->filter.count == 7, "filter chain truncates to kMaxFilterOps");
        check(!warnings.empty(), "filter chain warns when truncated");
        auto f2 = anim::parse_css_value(anim::CssProperty::Filter, "brightness(3) blur(8px)");
        check(f2.has_value(), "filter chain second parse");
        if (f2) {
            auto mid = anim::interpolate_css_value(anim::CssProperty::Filter, *filter, *f2, 0.5f);
            check(mid.kind == anim::CssValueKind::Filter && mid.filter.count >= 1,
                  "filter chain interpolates");
        }
        const Color filtered = apply_filter_color(filter->filter, Color{200, 100, 50, 255});
        check(filtered.a <= 255, "filter CPU reference runs");
    }
    auto clip = anim::parse_css_value(anim::CssProperty::ClipPath,
                                      "polygon(50% 0%, 100% 100%, 0% 100%)", &error);
    check(clip && clip->kind == anim::CssValueKind::ClipPath &&
              clip->clip_path.kind == ClipPathKind::Polygon && clip->clip_path.point_count == 3,
          "clip-path polygon parses");
    auto clip2 = anim::parse_css_value(anim::CssProperty::ClipPath,
                                       "circle(40% at 50% 50%)", &error);
    auto clip_mid = clip && clip2
                        ? anim::interpolate_css_value(anim::CssProperty::ClipPath, *clip, *clip2, 0.5f)
                        : anim::CssValue{};
    check(clip_mid.kind == anim::CssValueKind::ClipPath, "clip-path interpolation kind mismatch snaps");
    auto inset = anim::parse_css_value(anim::CssProperty::ClipPath, "inset(10% 20px 5% 0px)", &error);
    auto inset2 = anim::parse_css_value(anim::CssProperty::ClipPath, "inset(20% 40px 10% 0px)", &error);
    if (inset && inset2) {
        auto mid = anim::interpolate_css_value(anim::CssProperty::ClipPath, *inset, *inset2, 0.5f);
        check_near(mid.clip_path.inset[0].value, 15.0f, "clip-path inset interpolates");
    }
    auto grad = anim::parse_css_value(anim::CssProperty::BackgroundImage,
                                      "linear-gradient(90deg, #ff0000 0%, #00ff00 50%, #0000ff 100%)",
                                      &error, &warnings);
    check(grad && grad->kind == anim::CssValueKind::Gradient && grad->gradient.stop_count == 3 &&
              near(grad->gradient.angle, 0.0f),
          "linear-gradient three stops parse");
    auto grad2 = anim::parse_css_value(anim::CssProperty::BackgroundImage,
                                       "linear-gradient(180deg, #0000ff, #ff0000)", &error);
    if (grad && grad2) {
        auto mid = anim::interpolate_css_value(anim::CssProperty::BackgroundImage, *grad, *grad2, 0.5f);
        check_near(mid.gradient.from.r, 127.5f, "gradient colour interpolates", 2.0f);
        auto css = anim::gradient_to_css(mid.gradient);
        check(!css.empty() && css != "none", "gradient serializes to CSS");
    }
    auto radial = anim::parse_css_value(anim::CssProperty::BackgroundImage,
                                        "radial-gradient(circle at 50% 50%, #fff, #000)", &error);
    check(radial && radial->gradient.kind == GradientKind::Radial, "radial-gradient parses");
    auto t3 = anim::parse_transform_list(
        "perspective(600px) translate3d(10px, 0px, 20px) rotateY(30deg) rotateX(10deg) scale3d(1, 2, 1)",
        &error, &warnings);
    check(t3.has_value(), "3D transform list parses");
    if (t3) {
        check(anim::transform_has_3d(*t3), "3D transform detected");
        const Mat4 m = transform_list_matrix(*t3, 100.0f, 50.0f);
        float sx = 0, sy = 0, w = 0;
        check(project_point(m, 10.0f, 20.0f, 0.0f, &sx, &sy, &w), "3D matrix projects a point");
        check(std::isfinite(sx) && std::isfinite(sy), "3D projection finite");
        Style st;
        anim::CssValue tv;
        tv.kind = anim::CssValueKind::Transform;
        tv.transform = *t3;
        anim::write_css_property(st, anim::CssProperty::Transform, tv);
        check(st.transform_matrix_valid && !mat4_is_identity(st.transform_matrix),
              "3D transform writes matrix into Style");
    }
    auto m3 = anim::parse_transform_list(
        "matrix3d(1,0,0,0, 0,1,0,0, 0,0,1,0, 0,0,0,1)", &error);
    check(m3.has_value(), "matrix3d parses");
    auto auto_w = anim::parse_css_value(anim::CssProperty::Width, "auto", &error);
    check(auto_w && auto_w->length.unit == anim::CssLength::Unit::Auto, "width auto parses");
    auto pct_w = anim::parse_css_value(anim::CssProperty::Width, "50%", &error);
    check(pct_w && pct_w->length.unit == anim::CssLength::Unit::Percent, "width percent parses");
    auto decls = anim::parse_css_declaration("padding", "8px 16px", &error);
    check(decls && decls->size() == 4, "padding shorthand expands to four sides");
    if (decls && decls->size() == 4) {
        check_near(decls->at(0).value.length.value, 8.0f, "padding shorthand top");
        check_near(decls->at(1).value.length.value, 16.0f, "padding shorthand right");
    }
    auto gap_decl = anim::parse_css_declaration("gap", "4px 12px", &error);
    check(gap_decl && gap_decl->size() == 2 &&
              gap_decl->at(0).property == anim::CssProperty::RowGap &&
              gap_decl->at(1).property == anim::CssProperty::ColumnGap,
          "gap shorthand splits row/column");
    (void)warnings;
}

} // namespace

int main() {
    test_layout_properties();
    test_percent_self_relayout();
    test_paint_visibility_and_dynamic_tracker();
    test_auto_keywords();
    test_flip();
    test_transitions_general();
    test_events_fake_clock();
    test_scroll_timelines();
    test_new_value_parsing();
    if (g_failures == 0) {
        std::printf("css runtime tests: all checks passed\n");
        return 0;
    }
    std::printf("css runtime tests: %d failure(s)\n", g_failures);
    return 1;
}
