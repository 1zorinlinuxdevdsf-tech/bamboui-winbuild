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

// Dedicated layout engine tests (P0.2): CSS-compatible shrink, sizing pass,
// wrap/grid, absolute/relative positioning, scroll exemption, aspect-ratio,
// auto-margins, measure memo keys and dirty-subtree relayout.
//
// Headless: builds Frames directly through the Element API and calls
// layout::compute()/relayout_dirty() from src/layout/layout.hpp.

#include <bamboo/bamboo.hpp>
#include <bamboo/components/button/ButtonApi.hpp>
#include <bamboo/core/frame.hpp>
#include <bamboo/core/inspector.hpp>

#include <bamboo/ui/layout.hpp>

#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

using namespace bamboo;

namespace {

int g_failures = 0;

void check(bool ok, const char* what) {
    if (!ok) {
        ++g_failures;
        std::printf("FAIL: %s\n", what);
    }
}

bool near(float a, float b, float eps = 0.05f) { return std::fabs(a - b) <= eps; }

void check_near(float a, float b, const char* what, float eps = 0.05f) {
    if (!near(a, b, eps)) {
        ++g_failures;
        std::printf("FAIL: %s (got %.3f, expected %.3f)\n", what, a, b);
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
    Scene(const Scene&) = delete;
    Scene& operator=(const Scene&) = delete;

    Element root() { return Element(frame.root()); }
    Rect rect(const Element& e) const { return frame.node(e.id()).rect; }
    void compute(float w, float h) {
        layout::compute(frame, frame.root(), w, h, 1.0f);
    }
};

void collect_rects(const Frame& f, NodeId id, std::vector<Rect>& out) {
    out.push_back(f.node(id).rect);
    for (const NodeId c : f.node(id).children) collect_rects(f, c, out);
}

std::vector<Rect> all_rects(const Frame& f) {
    std::vector<Rect> out;
    collect_rects(f, f.root(), out);
    return out;
}

bool rects_equal(const std::vector<Rect>& a, const std::vector<Rect>& b) {
    if (a.size() != b.size()) return false;
    for (size_t i = 0; i < a.size(); ++i) {
        if (!near(a[i].x, b[i].x) || !near(a[i].y, b[i].y) ||
            !near(a[i].w, b[i].w) || !near(a[i].h, b[i].h)) {
            return false;
        }
    }
    return true;
}

void test_shrink_default_fixed_widths() {
    Scene s;
    Element root = s.root();
    root.flex_row().gap(10.0f).h(px(100.0f));
    Element primary = div().w(px(214.0f)).h(px(52.0f));
    Element secondary = div().w(px(118.0f)).h(px(52.0f));
    root.child(primary).child(secondary);
    s.compute(300.0f, 100.0f);

    const Rect rp = s.rect(primary);
    const Rect rs = s.rect(secondary);
    check(rp.w < 214.0f && rp.w > 0.0f, "shrink: primary shrinks below fixed width");
    check(rs.w < 118.0f && rs.w > 0.0f, "shrink: secondary shrinks below fixed width");
    check_near(rp.w + rs.w + 10.0f, 300.0f, "shrink: children plus gap fit the panel");
    check(rs.x >= rp.x + rp.w + 10.0f - 0.05f, "shrink: secondary stays after primary + gap");
    check(rs.x + rs.w <= 300.0f + 0.05f, "shrink: no child escapes the panel");

    // Proportional CSS weights: both items with shrink 1 keep their ratio of
    // flex base sizes (214 / 118).
    check_near(rp.w / 214.0f, rs.w / 118.0f, "shrink: weights are proportional to base", 0.01f);
}

void test_shrink_min_floor_and_redistribution() {
    Scene s;
    Element root = s.root();
    root.flex_row().h(px(50.0f));
    Element a = div().w(px(200.0f)).h(px(20.0f)).min_w(px(190.0f));
    Element b = div().w(px(200.0f)).h(px(20.0f));
    root.child(a).child(b);
    s.compute(250.0f, 50.0f);

    const Rect ra = s.rect(a);
    const Rect rb = s.rect(b);
    check(ra.w >= 190.0f - 0.05f, "shrink: min_w is a hard floor");
    check_near(ra.w, 190.0f, "shrink: clamped item freezes at min_w");
    check_near(rb.w, 60.0f, "shrink: remaining deficit redistributed to other item");
    check_near(ra.w + rb.w, 250.0f, "shrink: redistribution still fits the row");
}

void test_shrink_zero_opt_out() {
    Scene s;
    Element root = s.root();
    root.flex_row().h(px(50.0f));
    Element fixed = div().w(px(150.0f)).h(px(20.0f)).shrink(0.0f);
    Element flexible = div().w(px(150.0f)).h(px(20.0f));
    root.child(fixed).child(flexible);
    s.compute(200.0f, 50.0f);

    check_near(s.rect(fixed).w, 150.0f, "shrink(0): opt-out keeps its full width");
    check_near(s.rect(flexible).w, 50.0f, "shrink(0): sibling absorbs the whole deficit");
    check_near(s.rect(fixed).w + s.rect(flexible).w, 200.0f, "shrink(0): fits the row");

    Scene s2;
    Element root2 = s2.root();
    root2.flex_row().h(px(50.0f));
    Element a = div().w(px(150.0f)).h(px(20.0f)).shrink(0.0f);
    Element b = div().w(px(150.0f)).h(px(20.0f)).shrink(0.0f);
    root2.child(a).child(b);
    s2.compute(200.0f, 50.0f);
    check_near(s2.rect(a).w, 150.0f, "shrink(0): first item does not shrink");
    check_near(s2.rect(b).w, 150.0f, "shrink(0): second item does not shrink");
}

void test_scroll_is_exempt_from_shrink() {
    Scene s;
    Element root = s.root();
    root.flex_col().scroll_enabled(true);
    Element a = div().h(px(80.0f)).w(px(50.0f));
    Element b = div().h(px(80.0f)).w(px(50.0f));
    root.child(a).child(b);
    s.compute(200.0f, 100.0f);

    check_near(s.rect(a).h, 80.0f, "scroll: content keeps natural height (first)");
    check_near(s.rect(b).h, 80.0f, "scroll: content keeps natural height (second)");
    check_near(s.frame.node(root.id()).scroll_content_h, 160.0f,
               "scroll: content height reports full overflow");

    Scene plain;
    Element root2 = plain.root();
    root2.flex_col();
    Element c = div().h(px(80.0f)).w(px(50.0f));
    Element d = div().h(px(80.0f)).w(px(50.0f));
    root2.child(c).child(d);
    plain.compute(200.0f, 100.0f);
    check(s.rect(a).h == 80.0f, "scroll: sanity");
    check_near(plain.rect(c).h, 50.0f, "non-scroll column shrinks default items");
    check_near(plain.rect(d).h, 50.0f, "non-scroll column second item shrinks");
}

void test_grow_and_basis() {
    Scene s;
    Element root = s.root();
    root.flex_row().gap(10.0f).h(px(40.0f));
    Element a = div().basis(px(50.0f)).grow(1.0f).h(px(20.0f));
    Element b = div().basis(px(50.0f)).grow(2.0f).h(px(20.0f));
    Element c = div().w(px(60.0f)).h(px(20.0f));
    root.child(a).child(b).child(c);
    s.compute(310.0f, 40.0f);

    check_near(s.rect(a).w, 50.0f + 130.0f / 3.0f, "grow+basis: item 1 share");
    check_near(s.rect(b).w, 50.0f + 260.0f / 3.0f, "grow+basis: item 2 share");
    check_near(s.rect(c).w, 60.0f, "grow+basis: fixed sibling untouched");
    check_near(s.rect(a).w + s.rect(b).w + s.rect(c).w + 20.0f, 310.0f,
               "grow+basis: totals match container");
}

void test_min_max_constraints() {
    Scene s;
    Element root = s.root();
    root.flex_col().w(px(400.0f)).h(px(200.0f));
    Element clamped_max = div().h(px(20.0f)).max_w(px(200.0f));
    Element clamped_min = div().w(px(100.0f)).h(px(20.0f)).min_w(px(150.0f));
    root.child(clamped_max).child(clamped_min);
    s.compute(400.0f, 200.0f);

    check_near(s.rect(clamped_max).w, 200.0f, "max_w caps stretched cross size");
    check_near(s.rect(clamped_min).w, 150.0f, "min_w floors explicit main size");
}

void test_percentages_and_aspect_ratio() {
    Scene s;
    Element root = s.root();
    root.flex_row().w(px(400.0f)).h(px(200.0f));
    Element a = div().w(pct(25.0f)).h(px(10.0f));
    Element b = div().w(pct(50.0f)).h(px(10.0f));
    root.child(a).child(b);
    s.compute(400.0f, 200.0f);
    check_near(s.rect(a).w, 100.0f, "percent: 25% of parent");
    check_near(s.rect(b).w, 200.0f, "percent: 50% of parent");

    Scene s2;
    Element root2 = s2.root();
    root2.flex_col().w(px(200.0f)).h(px(200.0f));
    Element ratio = div().w(pct(100.0f)).aspect_ratio(2.0f);
    Element pct_height = div().h(pct(50.0f)).w(px(40.0f));
    root2.child(ratio).child(pct_height);
    s2.compute(200.0f, 200.0f);
    check_near(s2.rect(ratio).w, 200.0f, "aspect-ratio: definite width");
    check_near(s2.rect(ratio).h, 100.0f, "aspect-ratio: derives height from width");
    check_near(s2.rect(pct_height).h, 100.0f, "percent: height resolves against filled parent");
}

void test_wrap() {
    Scene s;
    Element root = s.root();
    root.flex_row().wrap().w(px(250.0f)).h(px(100.0f)).gap(10.0f);
    Element a = div().w(px(100.0f)).h(px(30.0f));
    Element b = div().w(px(100.0f)).h(px(30.0f));
    Element c = div().w(px(100.0f)).h(px(30.0f));
    root.child(a).child(b).child(c);
    s.compute(250.0f, 100.0f);
    check_near(s.rect(a).y, 0.0f, "wrap: first item on first line");
    check_near(s.rect(b).y, 0.0f, "wrap: second item fits first line");
    check_near(s.rect(c).y, 40.0f, "wrap: third item wraps to next line after cross gap");
    check_near(s.rect(c).x, 0.0f, "wrap: wrapped line starts at content origin");

    Scene s2;
    Element root2 = s2.root();
    root2.flex_row().wrap().w(px(250.0f)).h(px(80.0f));
    Element wide = div().w(px(300.0f)).h(px(20.0f));
    root2.child(wide);
    s2.compute(250.0f, 80.0f);
    check_near(s2.rect(wide).w, 250.0f, "wrap: oversized line item shrinks to line width");
}

void test_grid_tracks_span_autofill() {
    Scene s;
    Element root = s.root();
    GridTemplate tpl;
    tpl.count = 3;
    tpl.tracks[0] = track_px(100.0f);
    tpl.tracks[1] = fr(1.0f);
    tpl.tracks[2] = fr(2.0f);
    root.grid().grid_cols(tpl).w(px(300.0f)).h(px(100.0f)).gap(10.0f);
    Element a = div().h(px(20.0f));
    Element b = div().h(px(20.0f));
    Element c = div().h(px(20.0f));
    root.child(a).child(b).child(c);
    s.compute(300.0f, 100.0f);
    check_near(s.rect(a).w, 100.0f, "grid: px track");
    check_near(s.rect(b).w, 60.0f, "grid: 1fr track");
    check_near(s.rect(c).w, 120.0f, "grid: 2fr track");
    check_near(s.rect(b).x, 110.0f, "grid: track gap respected (col 1)");
    check_near(s.rect(c).x, 180.0f, "grid: track gap respected (col 2)");

    Scene s2;
    Element root2 = s2.root();
    root2.grid().grid_cols(2).w(px(200.0f)).h(px(80.0f)).gap(10.0f);
    Element span = div().grid_span(2, 1).h(px(20.0f));
    Element next = div().h(px(20.0f));
    root2.child(span).child(next);
    s2.compute(200.0f, 80.0f);
    check_near(s2.rect(span).w, 200.0f, "grid: column span covers both tracks plus gap");
    check_near(s2.rect(next).x, 0.0f, "grid: item after full-span row starts next row");
    check(s2.rect(next).y > s2.rect(span).y + 15.0f, "grid: span pushes next item down");

    Scene s3;
    Element root3 = s3.root();
    root3.grid().grid_auto_fill(100.0f).w(px(330.0f)).h(px(120.0f)).gap(10.0f);
    Element g0 = div().h(px(20.0f));
    Element g1 = div().h(px(20.0f));
    Element g2 = div().h(px(20.0f));
    Element g3 = div().h(px(20.0f));
    root3.child(g0).child(g1).child(g2).child(g3);
    s3.compute(330.0f, 120.0f);
    const float col_w = (330.0f - 20.0f) / 3.0f;
    check_near(s3.rect(g0).w, col_w, "grid auto-fill: 3 columns size");
    check_near(s3.rect(g1).x, col_w + 10.0f, "grid auto-fill: second column position");
    check_near(s3.rect(g2).x, 2.0f * (col_w + 10.0f), "grid auto-fill: third column position");
    check_near(s3.rect(g3).y, 30.0f, "grid auto-fill: fourth item wraps to row 2");
}

void test_absolute_and_relative_padding_box() {
    Scene s;
    Element root = s.root();
    root.flex_row().w(px(200.0f)).h(px(100.0f)).p(10.0f);
    Element flow = div().w(px(40.0f)).h(px(20.0f));
    Element top_left = div().absolute().left(0.0f).top(0.0f).w(px(50.0f)).h(px(20.0f));
    Element bottom_right = div().absolute().right(5.0f).bottom(6.0f).w(px(30.0f)).h(px(20.0f));
    root.child(flow).child(top_left).child(bottom_right);
    s.compute(200.0f, 100.0f);

    check_near(s.rect(flow).x, 10.0f, "padding: in-flow child starts at content box");
    check_near(s.rect(flow).y, 10.0f, "padding: in-flow child top at content box");
    check_near(s.rect(top_left).x, 0.0f, "absolute: left=0 resolves against padding box");
    check_near(s.rect(top_left).y, 0.0f, "absolute: top=0 resolves against padding box");
    check_near(s.rect(bottom_right).x, 165.0f, "absolute: right inset against padding box");
    check_near(s.rect(bottom_right).y, 74.0f, "absolute: bottom inset against padding box");

    Scene s2;
    Element root2 = s2.root();
    root2.flex_row().w(px(200.0f)).h(px(50.0f));
    Element rel = div().w(px(40.0f)).h(px(20.0f)).left(7.0f).top(5.0f);
    Element after = div().w(px(40.0f)).h(px(20.0f));
    root2.child(rel).child(after);
    s2.compute(200.0f, 50.0f);
    check_near(s2.rect(rel).x, 7.0f, "relative: left offsets the box");
    check_near(s2.rect(rel).y, 5.0f, "relative: top offsets the box");
    check_near(s2.rect(after).x, 40.0f, "relative: offset does not move flow siblings");
}

void test_auto_margins() {
    Scene s;
    Element root = s.root();
    root.flex_row().w(px(300.0f)).h(px(100.0f));
    Element centered = div().w(px(100.0f)).h(px(20.0f)).margin_auto_x().margin_auto_y();
    root.child(centered);
    s.compute(300.0f, 100.0f);
    check_near(s.rect(centered).x, 100.0f, "auto-margin: centers on main axis");
    check_near(s.rect(centered).y, 40.0f, "auto-margin: centers on cross axis");
}

void test_fit_content_length() {
    Scene s;
    Element root = s.root();
    root.flex_col().w(px(200.0f)).h(px(80.0f));
    Element fitted = div().fit_width().min_w(px(80.0f)).h(px(20.0f));
    Element stretched = div().h(px(20.0f));
    root.child(fitted).child(stretched);
    s.compute(200.0f, 80.0f);
    check_near(s.rect(fitted).w, 80.0f, "fit_width: content size is not stretched in column");
    check_near(s.rect(stretched).w, 200.0f, "auto width still stretches in column");
}

void test_button_fit_content_compat() {
    Scene s;
    button::ButtonProps props;
    props.value = "Pausar";
    props.fit_content = true;
    props.width = 214.0f; // ignored when fit_content is explicit
    Element fit = button::build(props);
    check(fit.style().width.is_fit(), "button: fit_content uses Length::Fit");

    props.fit_content = false;
    props.width = 0.0f;
    Element legacy = button::build(props);
    check(legacy.style().width.is_auto(),
          "button: legacy width <= 0 still leaves width auto");

    props.width = 214.0f;
    Element fixed = button::build(props);
    check(fixed.style().width.unit == Length::Unit::Px &&
              near(fixed.style().width.value, 214.0f),
          "button: width > 0 remains a fixed px box");
}

void test_overflow_diagnostic_marker() {
    Scene s;
    Element root = s.root();
    root.flex_row().w(px(200.0f)).h(px(50.0f));
    Element a = div().w(px(150.0f)).h(px(20.0f)).shrink(0.0f);
    Element b = div().w(px(150.0f)).h(px(20.0f)).shrink(0.0f);
    root.child(a).child(b);
    s.compute(200.0f, 50.0f);
    check(rect_overflows_parent(s.rect(b), s.rect(root)),
          "diagnostic: shrinking opt-out keeps intentional overflow");
    const std::string dump = inspect_tree(s.frame);
    check(dump.find(" overflow=+") != std::string::npos,
          "diagnostic: textual inspector marks overflowing child");
}

void test_measure_memo_includes_avail_height() {
    Scene s;
    Element root = s.root();
    root.flex_col().w(px(120.0f)).h(px(100.0f));
    Element wrap = div().wrap().flex_col().w(px(60.0f));
    for (int i = 0; i < 4; ++i) {
        wrap.child(div().w(px(30.0f)).h(px(40.0f)));
    }
    root.child(wrap);
    const NodeId wrap_id = wrap.id();
    s.compute(120.0f, 100.0f);
    const float h_short = s.frame.node(wrap_id).intrinsic_h;
    check_near(h_short, 80.0f, "memo: wrapped column height at 100 px capacity");
    const uint32_t calls_before = s.frame.node(wrap_id).measure_calls;
    const uint32_t root_calls_before = s.frame.node(s.frame.root()).measure_calls;

    // Same generation and node count, same avail_w, different avail_h: the
    // wrap capacity changes, so the memo must re-measure.
    s.compute(120.0f, 300.0f);
    const float h_tall = s.frame.node(wrap_id).intrinsic_h;
    check_near(h_tall, 160.0f, "memo: wrapped column height at 300 px capacity");
    check(s.frame.node(wrap_id).measure_calls > calls_before,
          "memo: different avail_h is measured again");
    check(s.frame.node(s.frame.root()).measure_calls == root_calls_before,
          "memo: root with same avail_w/avail_h stays cached");

    // Identical sizes reuse the memo without re-measuring the root.
    const uint32_t calls_tall = s.frame.node(wrap_id).measure_calls;
    s.compute(120.0f, 300.0f);
    check(s.frame.node(wrap_id).measure_calls == calls_tall,
          "memo: identical avail_w/avail_h reuses measurement");

    // A fresh full layout at the tall size matches the re-measured result.
    Scene fresh;
    Element root2 = fresh.root();
    root2.flex_col().w(px(120.0f)).h(px(300.0f));
    Element wrap2 = div().wrap().flex_col().w(px(60.0f));
    for (int i = 0; i < 4; ++i) wrap2.child(div().w(px(30.0f)).h(px(40.0f)));
    root2.child(wrap2);
    fresh.compute(120.0f, 300.0f);
    check_near(fresh.rect(wrap2).h, 160.0f, "memo: fresh layout agrees");
    check(rects_equal(all_rects(s.frame), all_rects(fresh.frame)),
          "memo: cached then re-measured rects match fresh full layout");
}

void test_relayout_dirty_subtree() {
    Scene s;
    Element root = s.root();
    root.flex_row().w(px(400.0f)).h(px(200.0f)).gap(10.0f);
    Element panel_a = div().flex_col().w(px(160.0f)).h(px(100.0f)).gap(4.0f);
    Element a1 = div().w(px(40.0f)).h(px(20.0f));
    Element a2 = div().w(px(60.0f)).h(px(20.0f));
    panel_a.child(a1).child(a2);
    Element panel_b = div().flex_col().w(px(160.0f)).h(px(100.0f)).gap(4.0f);
    Element b1 = div().w(px(30.0f)).h(px(20.0f));
    Element b2 = div().w(px(30.0f)).h(px(20.0f));
    panel_b.child(b1).child(b2);
    root.child(panel_a).child(panel_b);
    s.compute(400.0f, 200.0f);

    const NodeId b_id = panel_b.id();
    const NodeId b1_id = b1.id();
    const NodeId b2_id = b2.id();
    const uint32_t b_calls = s.frame.node(b_id).measure_calls;
    const uint32_t b1_calls = s.frame.node(b1_id).measure_calls;
    const uint32_t b2_calls = s.frame.node(b2_id).measure_calls;

    check(!layout::relayout_dirty(s.frame, s.frame.root(), 1.0f),
          "dirty: no marked nodes returns false");

    a1.w(px(100.0f));
    // Mark the fixed-size panel (unchanged outer box) as dirty; the changed
    // child lives inside it, so relayout_dirty can isolate the subtree.
    panel_a.layout_dirty(true);
    check(layout::relayout_dirty(s.frame, s.frame.root(), 1.0f),
          "dirty: fixed-size subtree relayout succeeds");
    check_near(s.rect(a1).w, 100.0f, "dirty: changed node got its new width");
    check(s.frame.node(b_id).measure_calls == b_calls,
          "dirty: non-dirty sibling is not re-measured");
    check(s.frame.node(b1_id).measure_calls == b1_calls &&
              s.frame.node(b2_id).measure_calls == b2_calls,
          "dirty: non-dirty sibling descendants are not re-measured");

    bool any_dirty = false;
    for (NodeId id = 0; id < s.frame.node_count(); ++id) {
        if (s.frame.node(id).layout_dirty) any_dirty = true;
    }
    check(!any_dirty, "dirty: flags are consumed after relayout");

    // Final geometry must match a complete compute() of the same tree.
    Scene fresh;
    Element root2 = fresh.root();
    root2.flex_row().w(px(400.0f)).h(px(200.0f)).gap(10.0f);
    Element fa = div().flex_col().w(px(160.0f)).h(px(100.0f)).gap(4.0f);
    fa.child(div().w(px(100.0f)).h(px(20.0f)));
    fa.child(div().w(px(60.0f)).h(px(20.0f)));
    Element fb = div().flex_col().w(px(160.0f)).h(px(100.0f)).gap(4.0f);
    fb.child(div().w(px(30.0f)).h(px(20.0f)));
    fb.child(div().w(px(30.0f)).h(px(20.0f)));
    root2.child(fa).child(fb);
    fresh.compute(400.0f, 200.0f);
    check(rects_equal(all_rects(s.frame), all_rects(fresh.frame)),
          "dirty: incremental rects match full compute");

    // A dirty node without any definite-size ancestor cannot be isolated.
    Scene auto_scene;
    Element auto_root = auto_scene.root();
    Element loose = div();
    Element loose_child = div();
    loose.child(loose_child);
    auto_root.child(loose);
    auto_scene.compute(400.0f, 300.0f);
    loose_child.layout_dirty(true);
    check(!layout::relayout_dirty(auto_scene.frame, auto_scene.frame.root(), 1.0f),
          "dirty: auto-sized chain without fixed ancestor falls back");
    auto_scene.compute(400.0f, 300.0f);
    check(!auto_scene.frame.node(loose_child.id()).layout_dirty,
          "dirty: full compute clears dirty flags");
}

} // namespace

int main() {
    test_shrink_default_fixed_widths();
    test_shrink_min_floor_and_redistribution();
    test_shrink_zero_opt_out();
    test_scroll_is_exempt_from_shrink();
    test_grow_and_basis();
    test_min_max_constraints();
    test_percentages_and_aspect_ratio();
    test_wrap();
    test_grid_tracks_span_autofill();
    test_absolute_and_relative_padding_box();
    test_auto_margins();
    test_fit_content_length();
    test_button_fit_content_compat();
    test_overflow_diagnostic_marker();
    test_measure_memo_includes_avail_height();
    test_relayout_dirty_subtree();

    if (g_failures > 0) {
        std::printf("layout tests: %d failure(s)\n", g_failures);
        return 1;
    }
    std::printf("layout tests: OK\n");
    return 0;
}
