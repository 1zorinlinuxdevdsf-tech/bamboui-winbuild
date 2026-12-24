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

// CSS Animations / Transitions test suite: timing functions (keywords,
// cubic-bezier, steps, linear, legacy easings and springs), keyframes with
// percentages and per-keyframe easing, direction/fill/iterations/delay/
// play-state, composition, multiple layers per node, animatable properties,
// transitions, the CSS -> JSON converter, embedded v1+v2 clips and runtime
// integration through Anim::play_css.

#include <bamboo/anim/AnimClip.hpp>
#include <bamboo/anim/CssAnimation.hpp>
#include <bamboo/anim/CssEffect.hpp>
#include <bamboo/anim/CssParser.hpp>
#include <bamboo/anim/CssProperties.hpp>
#include <bamboo/anim/CssTransitions.hpp>
#include <bamboo/anim/Timing.hpp>
#include <bamboo/anim/anim.hpp>
#include <bamboo/core/app.hpp>
#include <bamboo/core/frame.hpp>
#include <bamboo/ui/element.hpp>
#include <bamboo/ui/theme.hpp>
#include <bamboo/component/registry.hpp>

#include "anim/library.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <map>
#include <set>
#include <span>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

using namespace bamboo;

namespace {

int g_failures = 0;

void check(bool ok, std::string_view what) {
    if (!ok) {
        ++g_failures;
        std::printf("FAIL: %.*s\n", int(what.size()), what.data());
    }
}

bool near(float a, float b, float eps = 1e-3f) { return std::fabs(a - b) <= eps; }

void check_near(float a, float b, const char* what, float eps = 1e-3f) {
    if (!near(a, b, eps)) {
        ++g_failures;
        std::printf("FAIL: %s (got %.5f, expected %.5f)\n", what, a, b);
    }
}

std::string read_file(const std::string& path) {
    std::ifstream stream(path, std::ios::binary);
    if (!stream) return {};
    std::ostringstream out;
    out << stream.rdbuf();
    return out.str();
}

class TestUi : public Ui {
public:
    TestUi() : m_theme(Theme::dark()) {}
    Theme& theme() override { return m_theme; }
    ComponentRegistry& components() override { return m_registry; }
    float scale() const override { return 1.0f; }
    float width() const override { return 1000.0f; }
    float height() const override { return 700.0f; }
    void request_repaint() override {}
    void show_overlay(std::string, const Props&, float, float) override {}
    void hide_overlay() override {}

private:
    Theme m_theme;
    ComponentRegistry m_registry;
};

anim::TimingFunction timing_of(const std::string& text) {
    std::string error;
    auto timing = anim::parse_timing_function(text, &error);
    if (!timing) {
        std::printf("FAIL: parse timing '%s': %s\n", text.c_str(), error.c_str());
        ++g_failures;
        return anim::TimingFunction::linear();
    }
    return *timing;
}

anim::CssTimelineResult layer_result(const anim::CssAnimationData* data, double local_ms,
                                    const Style& base,
                                    const anim::AnimationSpec* spec = nullptr) {
    anim::CssLayer layer{data, local_ms, false, spec};
    return anim::apply_css_layers(std::span<const anim::CssLayer>(&layer, 1), base);
}

Style sample_style(const anim::CssAnimationData* data, double local_ms, const Style& base,
                   const anim::AnimationSpec* spec = nullptr) {
    return layer_result(data, local_ms, base, spec).style;
}

std::shared_ptr<const anim::CssAnimationData> parse_css_json(const std::string& body) {
    std::string error;
    auto clip = anim::parse_clip(body, &error);
    if (!clip || !clip->css) {
        std::printf("FAIL: parse css clip: %s\n", error.c_str());
        ++g_failures;
        return nullptr;
    }
    return clip->css;
}

void test_timing() {
    // cubic-bezier solver: known browser values and overshoot.
    const auto ease = timing_of("ease");
    check_near(ease.evaluate(0.5f), 0.802403f, "ease(0.5)", 2e-3f);
    const auto ease_in = timing_of("ease-in");
    check_near(ease_in.evaluate(0.5f), 0.315356f, "ease-in(0.5)", 2e-3f);
    const auto ease_out = timing_of("ease-out");
    check_near(ease_out.evaluate(0.5f), 0.684644f, "ease-out(0.5)", 2e-3f);
    check_near(timing_of("ease-in-out").evaluate(0.5f), 0.5f, "ease-in-out(0.5)");
    check_near(timing_of("step-start").evaluate(0.0f), 1.0f, "step-start(0)");
    check_near(timing_of("step-start").evaluate(0.5f), 1.0f, "step-start(0.5)");
    check_near(timing_of("step-end").evaluate(0.5f), 0.0f, "step-end(0.5)");
    check_near(timing_of("step-end").evaluate(1.0f), 1.0f, "step-end(1)");

    const auto linear_bezier = timing_of("cubic-bezier(0.25, 0.25, 0.75, 0.75)");
    check_near(linear_bezier.evaluate(0.25f), 0.25f, "cubic-bezier linear 0.25", 1e-4f);
    check_near(linear_bezier.evaluate(0.5f), 0.5f, "cubic-bezier linear 0.5", 1e-4f);
    check_near(linear_bezier.evaluate(0.75f), 0.75f, "cubic-bezier linear 0.75", 1e-4f);
    const auto steep = timing_of("cubic-bezier(0.9, 0.0, 1.0, 0.1)");
    check(steep.evaluate(0.5f) < 0.05f, "cubic-bezier steep stays near 0 at 0.5");
    check_near(steep.evaluate(1.0f), 1.0f, "cubic-bezier steep(1)");

    const auto overshoot = timing_of("cubic-bezier(0.34, 1.56, 0.64, 1)");
    float peak = 0.0f;
    for (int i = 0; i <= 100; ++i) {
        peak = std::max(peak, overshoot.evaluate(float(i) / 100.0f));
    }
    check(peak > 1.03f, "cubic-bezier y control point overshoots");
    check_near(overshoot.evaluate(0.0f), 0.0f, "overshoot(0)");
    check_near(overshoot.evaluate(1.0f), 1.0f, "overshoot(1)");

    std::string error;
    check(!anim::parse_timing_function("cubic-bezier(-0.1, 0, 0.5, 1)", &error),
          "cubic-bezier rejects x1 < 0");
    check(!anim::parse_timing_function("cubic-bezier(0.1, 0, 1.5, 1)", &error),
          "cubic-bezier rejects x2 > 1");
    check(!anim::parse_timing_function("cubic-bezier(0.1, 0, 0.5)", &error),
          "cubic-bezier rejects three arguments");
    check(!anim::parse_timing_function("cubic-bezier(nan, 0, 0.5, 1)", &error),
          "cubic-bezier rejects non-finite values");

    // steps()
    const auto step_end = timing_of("steps(4, jump-end)");
    check_near(step_end.evaluate(0.0f), 0.0f, "steps end(0)");
    check_near(step_end.evaluate(0.24f), 0.0f, "steps end(0.24)");
    check_near(step_end.evaluate(0.25f), 0.25f, "steps end(0.25)");
    check_near(step_end.evaluate(0.74f), 0.5f, "steps end(0.74)");
    check_near(step_end.evaluate(0.99f), 0.75f, "steps end(0.99)");
    check_near(step_end.evaluate(1.0f), 1.0f, "steps end(1)");
    const auto step_start = timing_of("steps(4, jump-start)");
    check_near(step_start.evaluate(0.0f), 0.25f, "steps start(0)");
    check_near(step_start.evaluate(0.24f), 0.25f, "steps start(0.24)");
    check_near(step_start.evaluate(0.25f), 0.5f, "steps start(0.25)");
    check_near(step_start.evaluate(1.0f), 1.0f, "steps start(1)");
    const auto step_none = timing_of("steps(4, jump-none)");
    check_near(step_none.evaluate(0.0f), 0.0f, "steps none(0)");
    check_near(step_none.evaluate(0.24f), 0.0f, "steps none(0.24)");
    check_near(step_none.evaluate(0.25f), 1.0f / 3.0f, "steps none(0.25)");
    check_near(step_none.evaluate(0.99f), 1.0f, "steps none(0.99)");
    check_near(step_none.evaluate(1.0f), 1.0f, "steps none(1)");
    const auto step_both = timing_of("steps(4, jump-both)");
    check_near(step_both.evaluate(0.0f), 0.2f, "steps both(0)");
    check_near(step_both.evaluate(0.24f), 0.2f, "steps both(0.24)");
    check_near(step_both.evaluate(0.25f), 0.4f, "steps both(0.25)");
    check_near(step_both.evaluate(1.0f), 1.0f, "steps both(1)");
    check(!anim::parse_timing_function("steps(0)", &error), "steps(0) rejected");
    check(!anim::parse_timing_function("steps(1, jump-none)", &error),
          "steps(1, jump-none) rejected");
    check(!anim::parse_timing_function("steps(2.5, end)", &error),
          "non-integer steps rejected");
    check_near(timing_of("steps(2, start)").evaluate(0.0f), 0.5f,
               "steps start alias");

    // linear() with stops and implicit stop distribution.
    const auto lin = timing_of("linear(0, 0.25 75%, 1)");
    check_near(lin.evaluate(0.0f), 0.0f, "linear()(0)");
    check_near(lin.evaluate(0.375f), 0.125f, "linear()(0.375)");
    check_near(lin.evaluate(0.75f), 0.25f, "linear()(0.75)");
    check_near(lin.evaluate(0.875f), 0.625f, "linear()(0.875)");
    check_near(lin.evaluate(1.0f), 1.0f, "linear()(1)");
    check_near(timing_of("linear(0, 1)").evaluate(0.5f), 0.5f, "linear(0, 1)(0.5)");
    check_near(timing_of("linear(0, 0.5 30%, 1)").evaluate(0.65f), 0.75f,
               "linear() second segment");
    check(!anim::parse_timing_function("linear(0, 1 80%, 2 40%)", &error),
          "linear() rejects decreasing input positions");
    check(!anim::parse_timing_function("linear()", &error), "linear() empty rejected");

    // Legacy easings and springs stay available and match their old values.
    check_near(timing_of("in_quad").evaluate(0.5f), 0.25f, "legacy in_quad");
    check_near(timing_of("out_cubic").evaluate(0.5f), 0.875f, "legacy out_cubic");
    check_near(timing_of("out_back").evaluate(0.5f), 1.0876975f, "legacy out_back", 2e-3f);
    const auto spring = timing_of("spring_soft");
    check_near(spring.evaluate(0.0f), 0.0f, "spring_soft starts at 0", 2e-3f);
    check_near(spring.evaluate(1.0f), 1.0f, "spring_soft ends at 1", 2e-3f);
    float spring_peak = 0.0f;
    for (int i = 0; i <= 100; ++i) spring_peak = std::max(spring_peak, spring.evaluate(float(i) / 100.0f));
    check(spring_peak > 1.03f, "spring_soft overshoots");
    check(!anim::parse_timing_function("does_not_exist", &error),
          "parse_timing_function rejects unknown names");
    check_near(anim::legacy_timing("does_not_exist").evaluate(0.25f), 0.25f,
               "legacy_timing falls back to identity");
}

void test_properties() {
    check(anim::parse_css_property("background-color") == anim::CssProperty::BackgroundColor,
          "property registry background-color");
    check(anim::parse_css_property("background") == anim::CssProperty::BackgroundColor,
          "property registry background alias");
    check(anim::parse_css_property("backdrop-filter") == anim::CssProperty::BackdropFilter,
          "property registry backdrop-filter");
    check(anim::parse_css_property("offset_x") == anim::CssProperty::OffsetX,
          "legacy channel property accepted");
    check(anim::parse_css_property("width") == anim::CssProperty::Width,
          "layout property width is animatable");
    check(anim::css_property_is_layout(anim::CssProperty::Width) &&
              !anim::css_property_is_layout(anim::CssProperty::Opacity),
          "registry classifies layout vs paint");

    std::string error;
    auto white = anim::parse_css_color("#fff", &error);
    check(white && white->r == 255 && white->g == 255 && white->b == 255 && white->a == 255,
          "hex short color");
    auto hex8 = anim::parse_css_color("#11223344", &error);
    check(hex8 && hex8->r == 0x11 && hex8->g == 0x22 && hex8->b == 0x33 && hex8->a == 0x44,
          "hex 8 color");
    auto rgbc = anim::parse_css_color("rgb(255, 0, 128)", &error);
    check(rgbc && rgbc->r == 255 && rgbc->g == 0 && rgbc->b == 128, "rgb() color");
    auto rgba = anim::parse_css_color("rgba(10, 20, 30, 0.5)", &error);
    check(rgba && rgba->r == 10 && rgba->g == 20 && rgba->b == 30 &&
              std::abs(int(rgba->a) - 128) <= 1,
          "rgba() color");
    auto pct_alpha = anim::parse_css_color("rgb(10 20 30 / 50%)", &error);
    check(pct_alpha && std::abs(int(pct_alpha->a) - 128) <= 1, "modern rgb space syntax");
    check(!anim::parse_css_color("notacolor", &error), "unknown color rejected");

    std::vector<std::string> warnings;
    auto ops = anim::parse_transform_list(
        "translate(10px, 50%) scale(2) rotate(90deg) skewX(10deg)", &error, &warnings);
    check(ops.has_value(), "transform list parses");
    if (ops) {
        const anim::Transform2D t = anim::resolve_transform(*ops);
        check_near(t.tx_px, 10.0f, "transform translate px");
        check_near(t.ty_pct, 50.0f, "transform translate percent");
        check_near(t.scale_x, 2.0f, "transform scale x");
        check_near(t.scale_y, 2.0f, "transform scale y");
        check_near(t.rotate_deg, 90.0f, "transform rotate deg", 1e-2f);
        check_near(t.skew_x_deg, 10.0f, "transform skewX state", 1e-2f);
    }
    auto scaled = anim::parse_transform_list("scaleX(1.25) scaleY(0.5)", &error);
    if (scaled) {
        const auto t = anim::resolve_transform(*scaled);
        check_near(t.scale_x, 1.25f, "scaleX");
        check_near(t.scale_y, 0.5f, "scaleY");
    } else {
        check(false, "scaleX/scaleY parse");
    }
    auto mat = anim::parse_transform_list("matrix(1, 0, 0, 1, 5, 7)", &error);
    if (mat) {
        const auto t = anim::resolve_transform(*mat);
        check_near(t.tx_px, 5.0f, "matrix e translation");
        check_near(t.ty_px, 7.0f, "matrix f translation");
    } else {
        check(false, "matrix parse");
    }
    auto turn = anim::parse_transform_list("rotate(0.5turn)", &error);
    check(turn && near(anim::resolve_transform(*turn).rotate_deg, 180.0f, 0.05f),
          "rotate turn angle");
    std::vector<std::string> t3warn;
    auto t3 = anim::parse_transform_list("translate3d(1px, 2px, 3px)", &error, &t3warn);
    check(t3 && t3warn.empty(), "translate3d keeps z without warning");
    check(t3 && near(anim::resolve_transform(*t3).translate_z, 3.0f), "translate3d z parsed");
    auto persp = anim::parse_transform_list("perspective(100px)", &error);
    check(persp && anim::transform_has_3d(*persp), "perspective transform supported");
    check(!anim::parse_transform_list("nonsense(10px)", &error),
          "unknown transform function rejected");

    // Interpolating matching transform lists stays per function (full turns).
    auto a_ops = anim::parse_transform_list("translateX(0px) scale(1) rotate(0deg)", &error);
    auto b_ops = anim::parse_transform_list("translateX(10px) scale(2) rotate(360deg)", &error);
    if (a_ops && b_ops) {
        anim::CssValue a;
        a.kind = anim::CssValueKind::Transform;
        a.transform = *a_ops;
        anim::CssValue b;
        b.kind = anim::CssValueKind::Transform;
        b.transform = *b_ops;
        const auto mid = anim::interpolate_css_value(anim::CssProperty::Transform, a, b, 0.5f);
        const auto t = anim::resolve_transform(mid.transform);
        check_near(t.tx_px, 5.0f, "interpolate translateX");
        check_near(t.scale_x, 1.5f, "interpolate scale");
        check_near(t.rotate_deg, 180.0f, "interpolate rotate keeps full turn", 0.1f);
    }
    // Mismatched lists fall back to decomposed interpolate.
    auto m_a = anim::parse_transform_list("translateX(0px)", &error);
    auto m_b = anim::parse_transform_list("translateY(10px)", &error);
    if (m_a && m_b) {
        anim::CssValue a;
        a.kind = anim::CssValueKind::Transform;
        a.transform = *m_a;
        anim::CssValue b;
        b.kind = anim::CssValueKind::Transform;
        b.transform = *m_b;
        const auto mid = anim::interpolate_css_value(anim::CssProperty::Transform, a, b, 0.5f);
        const auto t = anim::resolve_transform(mid.transform);
        check_near(t.tx_px, 0.0f, "mismatched lists tx");
        check_near(t.ty_px, 5.0f, "mismatched lists ty");
    }

    auto radius = anim::parse_css_value(anim::CssProperty::BorderRadius, "4px 8px 12px 16px");
    check(radius && radius->radius.tl == 4.0f && radius->radius.tr == 8.0f &&
              radius->radius.br == 12.0f && radius->radius.bl == 16.0f,
          "border-radius four corners");
    auto radius2 = anim::parse_css_value(anim::CssProperty::BorderRadius, "4px 8px");
    check(radius2 && radius2->radius.tl == 4.0f && radius2->radius.tr == 8.0f &&
              radius2->radius.br == 4.0f && radius2->radius.bl == 8.0f,
          "border-radius two values");
    auto shadow = anim::parse_css_value(anim::CssProperty::BoxShadow,
                                        "0px 2px 4px 1px rgba(255, 255, 255, 0.5), 0px 6px 12px 0px #000000");
    check(shadow && shadow->shadows.count == 2, "box-shadow two layers");
    if (shadow) {
        check_near(shadow->shadows.layers[0].dy, 2.0f, "shadow dy");
        check_near(shadow->shadows.layers[0].blur, 4.0f, "shadow blur");
        check_near(shadow->shadows.layers[0].spread, 1.0f, "shadow spread");
        check(shadow->shadows.layers[0].color.a == 128, "shadow color alpha");
    }
    auto blur = anim::parse_css_value(anim::CssProperty::Filter, "blur(6px)");
    check(blur && near(blur->blur, 6.0f), "filter blur parse");
    auto bright = anim::parse_css_value(anim::CssProperty::Filter, "brightness(1.5)");
    check(bright && bright->kind == anim::CssValueKind::Filter &&
              bright->filter.count == 1 && bright->filter.ops[0].kind == FilterKind::Brightness,
          "filter brightness supported");
    auto op = anim::parse_css_value(anim::CssProperty::Opacity, "50%");
    check(op && near(op->number, 0.5f), "opacity percent parse");
    auto transform_none = anim::parse_css_value(anim::CssProperty::Transform, "none");
    check(transform_none && anim::transform_is_identity(transform_none->transform),
          "transform none is identity");
}

void test_keyframes_and_effects() {
    // Multiple selectors and per-keyframe timing function.
    const std::string multi = R"json({
      "schema": 2, "id": "test/css/multi", "scope": "test", "target": "*",
      "role": "css", "trigger": "manual", "description": "multi",
      "keyframes": {
        "0%, 100%": { "opacity": 0 },
        "50%": { "opacity": 1 }
      },
      "animation": { "duration_ms": 1000, "timing_function": "linear", "fill_mode": "both" }
    })json";
    auto multi_data = parse_css_json(multi);
    if (multi_data) {
        Style base;
        const auto v0 = layer_result(multi_data.get(), 0.0, base);
        const auto v25 = layer_result(multi_data.get(), 250.0, base);
        const auto v50 = layer_result(multi_data.get(), 500.0, base);
        const auto v75 = layer_result(multi_data.get(), 750.0, base);
        const auto v100 = layer_result(multi_data.get(), 1000.0, base);
        check_near(v0.style.opacity, 0.0f, "multi 0%");
        check_near(v25.style.opacity, 0.5f, "multi 25%");
        check_near(v50.style.opacity, 1.0f, "multi 50%");
        check_near(v75.style.opacity, 0.5f, "multi 75%");
        check_near(v100.style.opacity, 0.0f, "multi 100%");
    }

    const std::string per_key = R"json({
      "schema": 2, "id": "test/css/perkey", "scope": "test", "target": "*",
      "role": "css", "trigger": "manual", "description": "per key",
      "keyframes": {
        "0%": { "opacity": 0, "animation-timing-function": "steps(2, jump-end)" },
        "100%": { "opacity": 1 }
      },
      "animation": { "duration_ms": 1000, "timing_function": "linear" }
    })json";
    auto per_key_data = parse_css_json(per_key);
    if (per_key_data) {
        Style base;
        auto at = [&](double ms) {
            return sample_style(per_key_data.get(), ms, base)
                .opacity;
        };
        check_near(at(250.0), 0.0f, "per-keyframe steps at 25%");
        check_near(at(500.0), 0.5f, "per-keyframe steps at 50%");
        check_near(at(750.0), 0.5f, "per-keyframe steps at 75%");
        check_near(at(1000.0), 1.0f, "per-keyframe steps at 100%");
    }

    // Per-keyframe timing on the second segment.
    const std::string per_key2 = R"json({
      "schema": 2, "id": "test/css/perkey2", "scope": "test", "target": "*",
      "role": "css", "trigger": "manual", "description": "per key 2",
      "keyframes": {
        "0%": { "opacity": 0 },
        "50%": { "opacity": 0.5, "animation-timing-function": "steps(2, jump-start)" },
        "100%": { "opacity": 1 }
      },
      "animation": { "duration_ms": 1000, "timing_function": "linear" }
    })json";
    auto per_key2_data = parse_css_json(per_key2);
    if (per_key2_data) {
        Style base;
        auto at = [&](double ms) {
            return sample_style(per_key2_data.get(), ms, base)
                .opacity;
        };
        check_near(at(250.0), 0.25f, "first segment linear 25%");
        check_near(at(500.0), 0.5f, "second segment start 50%");
        check_near(at(625.0), 0.75f, "second segment steps start at 62.5%");
        check_near(at(1000.0), 1.0f, "second segment end");
    }

    // Implicit 0%/100% keyframes use the underlying value.
    const std::string implicit = R"json({
      "schema": 2, "id": "test/css/implicit", "scope": "test", "target": "*",
      "role": "css", "trigger": "manual", "description": "implicit",
      "keyframes": { "50%": { "opacity": 0.2 } },
      "animation": { "duration_ms": 1000, "timing_function": "linear" }
    })json";
    auto implicit_data = parse_css_json(implicit);
    if (implicit_data) {
        Style base;
        base.opacity = 0.8f;
        auto at = [&](double ms) {
            return sample_style(implicit_data.get(), ms, base)
                .opacity;
        };
        check_near(at(0.0), 0.8f, "implicit start from underlying");
        check_near(at(500.0), 0.2f, "implicit mid declared");
        check_near(at(1000.0), 0.8f, "implicit end from underlying");
    }

    // Parse validation errors.
    std::string error;
    auto bad_prop = anim::parse_clip(R"json({
      "schema": 2, "id": "test/css/bad", "scope": "test",
      "keyframes": { "from": { "mask-image": "x" }, "to": { "mask-image": "y" } },
      "animation": "100ms linear"
    })json", &error);
    check(!bad_prop.has_value(), "schema 2 rejects unsupported CSS property");
    auto bad_schema = anim::parse_clip(R"json({
      "schema": 3, "id": "test/css/bad", "scope": "test",
      "keyframes": { "from": { "opacity": 0 } },
      "animation": "100ms linear"
    })json", &error);
    check(!bad_schema.has_value(), "unsupported schema rejected");
    auto bad_timing = anim::parse_clip(R"json({
      "schema": 2, "id": "test/css/bad", "scope": "test",
      "keyframes": { "from": { "opacity": 0 } },
      "animation": "100ms cubic-bezier(2, 0, 0, 1)"
    })json", &error);
    check(!bad_timing.has_value(), "invalid timing function in animation rejected");
    auto missing_anim = anim::parse_clip(R"json({
      "schema": 2, "id": "test/css/bad", "scope": "test",
      "keyframes": { "from": { "opacity": 0 }, "to": { "opacity": 1 } }
    })json", &error);
    check(!missing_anim.has_value(), "schema 2 requires animation");

    // Shorthand animation string form.
    const std::string shorthand = R"json({
      "schema": 2, "id": "test/css/shorthand", "scope": "test", "target": "*",
      "role": "css", "trigger": "click", "description": "shorthand",
      "keyframes": {
        "from": { "opacity": 0, "transform": "translateY(10px)" },
        "to": { "opacity": 1, "transform": "translateY(0px)" }
      },
      "animation": "600ms cubic-bezier(0.2, 0.8, 0.2, 1) 120ms 2 alternate both paused add"
    })json";
    auto sh = anim::parse_clip(shorthand, &error);
    check(sh.has_value() && sh->is_css(), "shorthand animation parses: " + error);
    if (sh && sh->css) {
        const auto& spec = sh->css->spec;
        check(near(float(spec.duration_ms), 600.0f), "shorthand duration");
        check(near(float(spec.delay_ms), 120.0f), "shorthand delay");
        check(spec.timing.kind == anim::TimingKind::CubicBezier, "shorthand timing");
        check(near(float(spec.iterations), 2.0f), "shorthand iteration count");
        check(spec.direction == anim::AnimationDirection::Alternate, "shorthand direction");
        check(spec.fill == anim::FillMode::Both, "shorthand fill");
        check(spec.play_state == anim::PlayState::Paused, "shorthand play state");
        check(spec.composition == anim::Composition::Add, "shorthand composition");
    }

    // Phase semantics: delay, fill modes, directions, iteration count.
    anim::AnimationSpec spec;
    spec.duration_ms = 1000.0;
    spec.delay_ms = 200.0;
    spec.timing = anim::TimingFunction::linear();
    auto phase = anim::compute_css_phase(spec, 100.0);
    check(!phase.applies && !phase.active && !phase.finished, "fill none before delay");
    phase = anim::compute_css_phase(spec, 200.0);
    check(phase.applies && phase.active && near(phase.progress, 0.0f), "delay boundary active");
    phase = anim::compute_css_phase(spec, 700.0);
    check(phase.active && near(phase.progress, 0.5f), "mid progress");
    phase = anim::compute_css_phase(spec, 1200.0);
    check(!phase.active && phase.finished && !phase.applies, "fill none after");

    spec.fill = anim::FillMode::Backwards;
    phase = anim::compute_css_phase(spec, 100.0);
    check(phase.applies && near(phase.progress, 0.0f), "fill backwards before delay");
    phase = anim::compute_css_phase(spec, 1200.0);
    check(!phase.applies && phase.finished, "fill backwards after");
    spec.fill = anim::FillMode::Forwards;
    phase = anim::compute_css_phase(spec, 100.0);
    check(!phase.applies, "fill forwards before delay");
    phase = anim::compute_css_phase(spec, 1200.0);
    check(phase.applies && near(phase.progress, 1.0f), "fill forwards after");
    spec.fill = anim::FillMode::Both;
    phase = anim::compute_css_phase(spec, 100.0);
    check(phase.applies && near(phase.progress, 0.0f), "fill both before");
    phase = anim::compute_css_phase(spec, 1200.0);
    check(phase.applies && near(phase.progress, 1.0f), "fill both after");

    // Zero duration: after phase, only forwards/both fills apply.
    anim::AnimationSpec zero;
    zero.duration_ms = 0.0;
    zero.timing = anim::TimingFunction::linear();
    phase = anim::compute_css_phase(zero, 0.0);
    check(phase.finished && !phase.applies, "zero duration fill none");
    zero.fill = anim::FillMode::Forwards;
    phase = anim::compute_css_phase(zero, 0.0);
    check(phase.finished && phase.applies && near(phase.progress, 1.0f), "zero duration forwards");
    zero.fill = anim::FillMode::Backwards;
    phase = anim::compute_css_phase(zero, 0.0);
    check(phase.finished && !phase.applies, "zero duration backwards at t=0");

    // Directions.
    anim::AnimationSpec dir;
    dir.duration_ms = 1000.0;
    dir.timing = anim::TimingFunction::linear();
    dir.direction = anim::AnimationDirection::Reverse;
    phase = anim::compute_css_phase(dir, 250.0);
    check(near(phase.progress, 0.75f), "reverse progress");
    dir.fill = anim::FillMode::Backwards;
    dir.delay_ms = 100.0;
    phase = anim::compute_css_phase(dir, 0.0);
    check(phase.applies && near(phase.progress, 1.0f), "reverse backwards fill starts at 1");

    anim::AnimationSpec alt;
    alt.duration_ms = 500.0;
    alt.iterations = 3.0;
    alt.timing = anim::TimingFunction::linear();
    alt.direction = anim::AnimationDirection::Alternate;
    check(near(anim::compute_css_phase(alt, 125.0).progress, 0.25f), "alternate iter 0");
    check(near(anim::compute_css_phase(alt, 625.0).progress, 0.75f), "alternate iter 1");
    check(near(anim::compute_css_phase(alt, 1125.0).progress, 0.25f), "alternate iter 2");
    alt.direction = anim::AnimationDirection::AlternateReverse;
    check(near(anim::compute_css_phase(alt, 125.0).progress, 0.75f), "alternate-reverse iter 0");
    check(near(anim::compute_css_phase(alt, 625.0).progress, 0.25f), "alternate-reverse iter 1");
    alt.direction = anim::AnimationDirection::Normal;
    alt.fill = anim::FillMode::Forwards;
    phase = anim::compute_css_phase(alt, 1500.0);
    check(phase.applies && near(phase.progress, 1.0f), "finite iterations end with forwards");
    phase = anim::compute_css_phase(alt, 1499.0);
    check(phase.active, "still active before active duration");

    // Infinite iterations.
    anim::AnimationSpec inf;
    inf.duration_ms = 400.0;
    inf.infinite = true;
    inf.timing = anim::TimingFunction::linear();
    phase = anim::compute_css_phase(inf, 100.0);
    check(phase.active && near(phase.progress, 0.25f), "infinite first cycle");
    phase = anim::compute_css_phase(inf, 2100.0);
    check(phase.active && near(phase.progress, 0.25f), "infinite wraps cycles");
    check(!phase.finished, "infinite never finishes");

    // Loop override turns a finite clip into an endless one.
    phase = anim::compute_css_phase(spec, 5000.0, true);
    check(phase.active && !phase.finished, "loop_override never finishes");

    // Composition: replace, add, accumulate against underlying.
    const std::string add_clip = R"json({
      "schema": 2, "id": "test/css/add", "scope": "test", "target": "*",
      "role": "css", "trigger": "manual", "description": "add",
      "keyframes": {
        "from": { "opacity": 0, "transform": "translateX(0px) scale(1)", "background-color": "#000000", "border-radius": "0px" },
        "to": { "opacity": 0.4, "transform": "translateX(5px) scale(1.5)", "background-color": "#14283c", "border-radius": "8px" }
      },
      "animation": { "duration_ms": 1000, "timing_function": "linear", "fill_mode": "forwards", "composition": "add" }
    })json";
    auto add_data = parse_css_json(add_clip);
    if (add_data) {
        Style base;
        base.opacity = 0.5f;
        base.bg = Color{100, 100, 100, 255};
        base.radius = Radius4{4.0f, 4.0f, 4.0f, 4.0f};
        anim::Transform2D base_t;
        base_t.tx_px = 10.0f;
        base_t.scale_x = base_t.scale_y = 2.0f;
        anim::CssValue base_tv;
        base_tv.kind = anim::CssValueKind::Transform;
        base_tv.transform = anim::transform_value_from_2d(base_t);
        anim::write_css_property(base, anim::CssProperty::Transform, base_tv);
        Style end = sample_style(add_data.get(), 1000.0, base);
        check_near(end.opacity, 0.9f, "composition add opacity");
        check(end.bg.r == 120 && end.bg.g == 140 && end.bg.b == 160,
              "composition add color channels clamp");
        check_near(end.radius.tl, 12.0f, "composition add border-radius");
        const auto t = anim::resolve_transform(anim::read_css_property(end, anim::CssProperty::Transform).transform);
        check_near(t.tx_px, 15.0f, "composition add transform translate");
        check_near(t.scale_x, 3.0f, "composition add transform scale multiplies");

        Style clamped_base;
        clamped_base.opacity = 0.8f;
        Style clamped = sample_style(add_data.get(), 1000.0, clamped_base);
        check_near(clamped.opacity, 1.0f, "composition add opacity clamps to 1");

        // Accumulate uses the same canonical transform accumulation rule.
        anim::AnimationSpec acc_spec = add_data->spec;
        acc_spec.composition = anim::Composition::Accumulate;
        anim::CssLayer acc_layer{add_data.get(), 1000.0, false, &acc_spec};
        Style acc = anim::apply_css_layers(std::span<const anim::CssLayer>(&acc_layer, 1), base).style;
        const auto at = anim::resolve_transform(anim::read_css_property(acc, anim::CssProperty::Transform).transform);
        check_near(at.tx_px, 15.0f, "composition accumulate translate");
        check_near(at.scale_x, 3.0f, "composition accumulate scale");

        // Replace ignores underlying values.
        anim::AnimationSpec rep_spec = add_data->spec;
        rep_spec.composition = anim::Composition::Replace;
        anim::CssLayer rep_layer{add_data.get(), 1000.0, false, &rep_spec};
        Style rep = anim::apply_css_layers(std::span<const anim::CssLayer>(&rep_layer, 1), base).style;
        check_near(rep.opacity, 0.4f, "composition replace opacity");
        check_near(rep.radius.tl, 8.0f, "composition replace radius");
        const auto rt = anim::resolve_transform(anim::read_css_property(rep, anim::CssProperty::Transform).transform);
        check_near(rt.tx_px, 5.0f, "composition replace translate");
        check(rep.bg.r == 20 && rep.bg.g == 40 && rep.bg.b == 60, "composition replace color");
    }

    // Multiple animations on one node compose in list order.
    const std::string shift_clip = R"json({
      "schema": 2, "id": "test/css/shift", "scope": "test", "target": "*",
      "role": "css", "trigger": "manual", "description": "shift",
      "keyframes": {
        "from": { "transform": "translateX(0px)" },
        "to": { "transform": "translateX(10px)" }
      },
      "animation": { "duration_ms": 1000, "timing_function": "linear", "fill_mode": "forwards" }
    })json";
    const std::string add_shift = R"json({
      "schema": 2, "id": "test/css/addshift", "scope": "test", "target": "*",
      "role": "css", "trigger": "manual", "description": "add shift",
      "keyframes": {
        "from": { "transform": "translateX(0px)" },
        "to": { "transform": "translateX(4px)" }
      },
      "animation": { "duration_ms": 1000, "timing_function": "linear", "fill_mode": "forwards", "composition": "add" }
    })json";
    auto shift_data = parse_css_json(shift_clip);
    auto add_shift_data = parse_css_json(add_shift);
    if (shift_data && add_shift_data) {
        Style base;
        const std::vector<anim::CssLayer> layers = {
            {shift_data.get(), 500.0, false, nullptr},
            {add_shift_data.get(), 500.0, false, nullptr},
        };
        const Style out = anim::apply_css_layers(layers, base).style;
        const auto t = anim::resolve_transform(anim::read_css_property(out, anim::CssProperty::Transform).transform);
        check_near(t.tx_px, 7.0f, "multiple layers replace then add at 50%");
        const std::vector<anim::CssLayer> reversed = {
            {add_shift_data.get(), 500.0, false, nullptr},
            {shift_data.get(), 500.0, false, nullptr},
        };
        const Style out2 = anim::apply_css_layers(reversed, base).style;
        const auto t2 = anim::resolve_transform(anim::read_css_property(out2, anim::CssProperty::Transform).transform);
        check_near(t2.tx_px, 5.0f, "multiple layers order changes composition");
    }

    // Painted properties bridge and intermediate values.
    const std::string paint_clip = R"json({
      "schema": 2, "id": "test/css/paint", "scope": "test", "target": "*",
      "role": "css", "trigger": "manual", "description": "paint",
      "keyframes": {
        "from": {
          "opacity": 0,
          "transform": "translate(10px, 25%) scale(1.5) rotate(0deg) skewX(0deg)",
          "background-color": "#000000",
          "color": "#111111",
          "border-color": "#222222",
          "border-radius": "4px",
          "box-shadow": "0px 2px 4px 0px #000000",
          "filter": "blur(0px)"
        },
        "to": {
          "opacity": 1,
          "transform": "translate(20px, 50%) scale(2) rotate(90deg) skewX(10deg)",
          "background-color": "#ffffff",
          "color": "#eeeeee",
          "border-color": "#cccccc",
          "border-radius": "16px",
          "box-shadow": "0px 8px 16px 4px #ffffff",
          "filter": "blur(6px)"
        }
      },
      "animation": { "duration_ms": 1000, "timing_function": "linear", "fill_mode": "both" }
    })json";
    auto paint_data = parse_css_json(paint_clip);
    if (paint_data) {
        Style base;
        Style mid = sample_style(paint_data.get(), 500.0, base);
        check_near(mid.opacity, 0.5f, "paint mid opacity");
        check_near(mid.anim_offset_x, 15.0f, "paint mid translate px");
        check_near(mid.anim_translate_pct_y, 37.5f, "paint mid translate pct");
        check_near(mid.anim_scale_x, 1.75f, "paint mid scale x");
        check_near(mid.anim_scale_y, 1.75f, "paint mid scale y");
        check_near(mid.anim_rotate_deg, 45.0f, "paint mid rotate state");
        check_near(mid.anim_skew_x_deg, 5.0f, "paint mid skew state", 0.2f);
        check(mid.bg.r >= 127 && mid.bg.r <= 128, "paint mid background color");
        check(mid.text_color.r >= 126 && mid.text_color.r <= 128, "paint mid text color");
        check(mid.border_color.r >= 118 && mid.border_color.r <= 119, "paint mid border color");
        check_near(mid.radius.tl, 10.0f, "paint mid radius");
        check(mid.shadows.count == 1, "paint mid shadow count");
        if (mid.shadows.count == 1) {
            check_near(mid.shadows.layers[0].dy, 5.0f, "paint mid shadow dy");
            check_near(mid.shadows.layers[0].blur, 10.0f, "paint mid shadow blur");
            check_near(mid.shadows.layers[0].spread, 2.0f, "paint mid shadow spread");
        }
        check(mid.effect.kind == EffectKind::Blur && near(mid.effect.blur, 3.0f),
              "paint mid blur effect");
        Style end = sample_style(paint_data.get(), 1000.0, base);
        check_near(end.anim_rotate_deg, 90.0f, "paint end rotate state");
        check(end.bg.r == 255 && end.bg.g == 255 && end.bg.b == 255, "paint end white");
    }

    // Four-corner radius and shadow add.
    const std::string radius_clip = R"json({
      "schema": 2, "id": "test/css/radius", "scope": "test", "target": "*",
      "role": "css", "trigger": "manual", "description": "radius",
      "keyframes": {
        "from": { "border-radius": "1px 2px 3px 4px" },
        "to": { "border-radius": "5px 6px 7px 8px" }
      },
      "animation": { "duration_ms": 1000, "timing_function": "linear" }
    })json";
    auto radius_data = parse_css_json(radius_clip);
    if (radius_data) {
        Style base;
        Style mid = sample_style(radius_data.get(), 500.0, base);
        check_near(mid.radius.tl, 3.0f, "corner tl mid");
        check_near(mid.radius.tr, 4.0f, "corner tr mid");
        check_near(mid.radius.br, 5.0f, "corner br mid");
        check_near(mid.radius.bl, 6.0f, "corner bl mid");
    }
}

void test_transitions() {
    std::string error;
    std::vector<std::string> warnings;
    auto list = anim::parse_transition_shorthand(
        "opacity 200ms ease, transform 300ms cubic-bezier(0.2, 0, 0, 1) 50ms", &error, &warnings);
    check(list.has_value(), "transition shorthand parses: " + error);
    if (list) {
        check(list->specs.size() == 2, "transition shorthand two items");
        if (list->specs.size() == 2) {
            check(list->specs[0].property == anim::CssProperty::Opacity, "transition 0 property");
            check(near(float(list->specs[0].duration_ms), 200.0f), "transition 0 duration");
            check(list->specs[0].timing.kind == anim::TimingKind::CubicBezier, "transition 0 ease keyword");
            check(list->specs[1].property == anim::CssProperty::Transform, "transition 1 property");
            check(near(float(list->specs[1].duration_ms), 300.0f), "transition 1 duration");
            check(near(float(list->specs[1].delay_ms), 50.0f), "transition 1 delay");
            check(list->specs[1].timing.kind == anim::TimingKind::CubicBezier, "transition 1 bezier");
        }
        check(near(float(anim::transition_total_ms(*list)), 350.0f), "transition total ms");
    }

    std::vector<std::string> longhand_warnings;
    auto longhand = anim::parse_transition_css(
        "transition-property: opacity, background-color;"
        "transition-duration: 200ms, 1s;"
        "transition-timing-function: linear, steps(2, end);"
        "transition-delay: 0ms, 100ms;", &error, &longhand_warnings);
    check(longhand.has_value(), "transition longhands parse: " + error);
    if (longhand) {
        check(longhand->specs.size() == 2, "transition longhand two specs");
        if (longhand->specs.size() == 2) {
            check(longhand->specs[1].property == anim::CssProperty::BackgroundColor,
                  "longhand second property");
            check(near(float(longhand->specs[1].duration_ms), 1000.0f), "longhand 1s duration");
            check(near(float(longhand->specs[1].delay_ms), 100.0f), "longhand delay");
            check(longhand->specs[1].timing.kind == anim::TimingKind::Steps,
                  "longhand steps timing");
            check(longhand->specs[1].timing.steps == 2, "longhand steps count");
        }
    }
    auto cycling = anim::parse_transition_css(
        "transition-property: opacity, color, border-color;"
        "transition-duration: 100ms, 200ms;", &error);
    check(cycling && cycling->specs.size() == 3 &&
              near(float(cycling->specs[2].duration_ms), 100.0f),
          "transition duration list cycles");
    auto all = anim::parse_transition_shorthand("150ms ease-in", &error);
    check(all && all->specs.size() == 1 && all->specs[0].all,
          "transition shorthand defaults to all");
    auto as_longhand = anim::parse_transition_css(
        "transition: opacity 120ms linear;", &error);
    check(as_longhand && as_longhand->specs.size() == 1 &&
              as_longhand->specs[0].property == anim::CssProperty::Opacity,
          "transition declarations may contain the shorthand");
    check(!anim::parse_transition_shorthand("opacity nope", &error).has_value(),
          "invalid transition token rejected");
    check(!anim::parse_transition_css("transition-duration: nope;", &error).has_value(),
          "invalid transition duration rejected");
    auto busy = anim::parse_transition_shorthand("mask-image 200ms ease", &error, &warnings);
    check(busy.has_value() && !warnings.empty(), "unknown transition property warns");

    // Easing progress with delay and cubic timing.
    anim::TransitionSpec spec;
    spec.duration_ms = 200.0;
    spec.delay_ms = 100.0;
    spec.timing = anim::TimingFunction::linear();
    check(near(anim::transition_eased_progress(spec, 50.0), 0.0f), "transition before delay");
    check(near(anim::transition_eased_progress(spec, 100.0), 0.0f), "transition at delay start");
    check(near(anim::transition_eased_progress(spec, 200.0), 0.5f), "transition mid");
    check(near(anim::transition_eased_progress(spec, 300.0), 1.0f), "transition end");
    check(near(anim::transition_eased_progress(spec, 900.0), 1.0f), "transition after end");

    Style from;
    from.opacity = 1.0f;
    from.bg = Color{0, 0, 0, 255};
    from.radius = Radius4{0, 0, 0, 0};
    from.anim_offset_x = 0.0f;
    from.anim_scale = 1.0f;
    Style to;
    to.opacity = 0.0f;
    to.bg = Color{255, 255, 255, 255};
    to.radius = Radius4{8, 8, 8, 8};
    to.anim_offset_x = 10.0f;
    to.anim_scale = 2.0f;
    to.translate_pct_x = 0.0f;
    to.anim_scale_x = 1.0f;
    to.anim_scale_y = 1.0f;

    auto blend_specs = anim::parse_transition_shorthand(
        "opacity 200ms linear, background-color 400ms linear 100ms, transform 300ms ease-in", &error);
    check(blend_specs.has_value(), "transition blend specs parse");
    if (blend_specs) {
        bool done = false;
        Style s0 = anim::blend_transition_style(from, to, *blend_specs, 0.0, &done);
        check(!done, "transition not done at 0");
        check_near(s0.opacity, 1.0f, "blend opacity at 0");
        check(s0.bg.r == 0, "blend bg at 0");
        check_near(s0.radius.tl, 8.0f, "unlisted property snaps to target");
        check_near(s0.anim_offset_x, 0.0f, "transform starts at from");

        Style s100 = anim::blend_transition_style(from, to, *blend_specs, 100.0, &done);
        check_near(s100.opacity, 0.5f, "opacity linear at 100/200");
        check(s100.bg.r == 0, "background-color still delayed at 100");

        Style s300 = anim::blend_transition_style(from, to, *blend_specs, 300.0, &done);
        check_near(s300.opacity, 0.0f, "opacity done at 300");
        check(s300.bg.r >= 127 && s300.bg.r <= 128, "background-color mid at 300");
        check(!done, "background transition not done at 300");

        Style s500 = anim::blend_transition_style(from, to, *blend_specs, 500.0, &done);
        check(done, "transition done at 500");
        check(s500.bg.r == 255 && s500.bg.g == 255, "background final");
        check_near(s500.anim_offset_x, 10.0f, "transform final tx");
        const anim::Transform2D final_t = anim::resolve_transform(
            anim::read_css_property(s500, anim::CssProperty::Transform).transform);
        check_near(final_t.scale_x, 2.0f, "transform final scale x");
        check_near(final_t.scale_y, 2.0f, "transform final scale y");
    }
}

void test_converter() {
    const std::string fade_css = R"css(
      @keyframes fadeInUp {
        from { opacity: 0; transform: translate3d(0, 40px, 0); }
        to { opacity: 1; transform: translate3d(0, 0, 0); }
      }
      .fade { animation: fadeInUp 600ms cubic-bezier(0.2, 0.8, 0.2, 1) 100ms both; }
    )css";
    anim::CssParseOptions opts;
    opts.id = "global/css/fade_in_up_converted";
    opts.trigger = "enter";
    opts.description = "Converted fadeInUp";
    auto res = anim::css_to_clip_json(fade_css, opts);
    check(res.ok, "converter fadeInUp ok");
    if (res.ok) {
        check(res.keyframes_name == "fadeInUp", "converter keyframes name");
        check(res.animation_name == "fadeInUp", "converter animation name");
        bool has_z_warning = false;
        for (const auto& w : res.warnings) {
            if (w.find("translate3d") != std::string::npos && w.find("z") != std::string::npos) {
                has_z_warning = true;
            }
        }
        check(!has_z_warning, "converter keeps translate3d z");
        std::string error;
        auto clip = anim::parse_clip(res.json, &error);
        check(clip.has_value() && clip->is_css(), "converted fadeInUp parses: " + error);
        if (clip && clip->css) {
            const auto& spec = clip->css->spec;
            check(near(float(spec.duration_ms), 600.0f), "converted fade duration");
            check(near(float(spec.delay_ms), 100.0f), "converted fade delay");
            check(spec.fill == anim::FillMode::Both, "converted fade fill both");
            check(spec.timing.kind == anim::TimingKind::CubicBezier, "converted fade bezier");
            check(clip->css->keyframes.size() == 2, "converted fade two keyframes");
            Style base;
            const Style mid = sample_style(clip->css.get(), 300.0, base);
            check(mid.opacity > 0.5f && mid.opacity < 1.0f, "converted fade mid opacity");
            check(mid.anim_offset_y > 0.0f && mid.anim_offset_y < 40.0f,
                  "converted fade mid translateY");
        }
    }

    const std::string bounce_css = R"css(
      @keyframes bounceIn {
        0% { opacity: 0; transform: scale(0.3); }
        20% { opacity: 1; transform: scale(1.1); }
        40% { transform: scale(0.9); }
        60% { opacity: 1; transform: scale(1.03); }
        80% { transform: scale(0.97); }
        100% { opacity: 1; transform: scale(1); }
      }
      .pop {
        animation-name: bounceIn;
        animation-duration: 0.72s;
        animation-timing-function: cubic-bezier(0.215, 0.61, 0.355, 1);
        animation-fill-mode: both;
        animation-iteration-count: 2;
        animation-direction: alternate;
        animation-play-state: paused;
        animation-composition: add;
      }
    )css";
    anim::CssParseOptions bounce_opts;
    bounce_opts.id = "global/css/bounce_in_converted";
    auto bres = anim::css_to_clip_json(bounce_css, bounce_opts);
    check(bres.ok, "converter bounceIn longhands ok");
    if (bres.ok) {
        std::string error;
        auto clip = anim::parse_clip(bres.json, &error);
        check(clip && clip->css, "converted bounceIn parses: " + error);
        if (clip && clip->css) {
            check(clip->css->keyframes.size() == 6, "converted bounceIn six keyframes");
            const auto& s = clip->css->spec;
            check(near(float(s.duration_ms), 720.0f), "converted bounce duration 0.72s");
            check(s.fill == anim::FillMode::Both, "converted bounce fill");
            check(near(float(s.iterations), 2.0f), "converted bounce iterations");
            check(s.direction == anim::AnimationDirection::Alternate, "converted bounce direction");
            check(s.play_state == anim::PlayState::Paused, "converted bounce paused");
            check(s.composition == anim::Composition::Add, "converted bounce composition");
        }
    }

    const std::string shake_css = R"css(
      @keyframes shakeX {
        10%, 30%, 50%, 70%, 90% { transform: translateX(-5px); }
        20%, 40%, 60%, 80% { transform: translateX(5px); }
      }
      .shake { animation: shakeX 520ms linear; }
    )css";
    anim::CssParseOptions shake_opts;
    shake_opts.id = "global/css/shake_x_converted";
    shake_opts.trigger = "click";
    auto sres = anim::css_to_clip_json(shake_css, shake_opts);
    check(sres.ok, "converter shakeX multiple selectors ok");
    if (sres.ok) {
        std::string error;
        auto clip = anim::parse_clip(sres.json, &error);
        check(clip && clip->css, "converted shakeX parses: " + error);
        if (clip && clip->css) {
            check(clip->css->keyframes.size() == 9, "converted shakeX nine offsets");
            Style base;
            const Style at10 = sample_style(clip->css.get(), 52.0, base);
            check_near(at10.anim_offset_x, -5.0f, "shakeX at 10% negative", 0.01f);
            const Style at20b = sample_style(clip->css.get(), 104.0, base);
            check_near(at20b.anim_offset_x, 5.0f, "shakeX at 20% positive", 0.01f);
            const Style at0 = sample_style(clip->css.get(), 0.0, base);
            check_near(at0.anim_offset_x, 0.0f, "shakeX implicit start from underlying");
        }
    }

    const std::string pulse_css = R"css(
      @keyframes pulse {
        0%, 100% { transform: scale(1); opacity: 1; }
        50% { transform: scale(1.05); opacity: 0.7; }
      }
      .p { animation: pulse 1.4s ease-in-out infinite alternate; }
    )css";
    anim::CssParseOptions pulse_opts;
    pulse_opts.id = "global/css/pulse_converted";
    auto pres = anim::css_to_clip_json(pulse_css, pulse_opts);
    check(pres.ok, "converter pulse ok");
    if (pres.ok) {
        std::string error;
        auto clip = anim::parse_clip(pres.json, &error);
        check(clip && clip->css && clip->css->spec.infinite, "converted pulse infinite");
        if (clip && clip->css) {
            check(clip->loop, "converted infinite clip is loopable");
            check(clip->css->spec.direction == anim::AnimationDirection::Alternate,
                  "converted pulse alternate");
        }
    }

    const std::string spin_css = R"css(
      @keyframes spin { from { transform: rotate(0deg); } to { transform: rotate(360deg); } }
      .s { animation: spin 2s linear infinite; }
    )css";
    anim::CssParseOptions spin_opts;
    spin_opts.id = "global/css/spin_converted";
    auto spres = anim::css_to_clip_json(spin_css, spin_opts);
    check(spres.ok, "converter spin ok");
    if (spres.ok) {
        std::string error;
        auto clip = anim::parse_clip(spres.json, &error);
        check(clip && clip->css, "converted spin parses");
        if (clip && clip->css) {
            Style base;
            const Style half = sample_style(clip->css.get(), 1000.0, base);
            check_near(half.anim_rotate_deg, 180.0f, "spin mid rotation state", 0.1f);
            Style end = sample_style(clip->css.get(), 2000.0, base);
            const Style after = sample_style(clip->css.get(), 3000.0, base);
            check(std::isfinite(end.anim_rotate_deg) && std::isfinite(after.anim_rotate_deg),
                  "spin samples finite");
        }
    }

    const std::string shimmer_css = R"css(
      @keyframes shimmer {
        0% { background-color: #161616; width: 0px; }
        50% { background-color: #2a2a2a; animation-timing-function: steps(2, end); }
        100% { background-color: #161616; width: 100%; background-image: linear-gradient(90deg, #000, #fff); clip-path: inset(0); }
      }
      .sk { animation: shimmer 1.2s steps(4, jump-none) infinite; }
    )css";
    anim::CssParseOptions sh_opts;
    sh_opts.id = "global/css/shimmer_converted";
    auto shres = anim::css_to_clip_json(shimmer_css, sh_opts);
    check(shres.ok, "converter shimmer with unsupported props ok");
    if (shres.ok) {
        auto has_warning = [&](const char* needle) {
            for (const auto& w : shres.warnings) {
                if (w.find(needle) != std::string::npos) return true;
            }
            return false;
        };
        check(!has_warning("width"), "converter supports width keyframes");
        check(!has_warning("background-image"), "converter supports background-image gradients");
        check(!has_warning("clip-path"), "converter supports clip-path");
        std::string error;
        auto clip = anim::parse_clip(shres.json, &error);
        check(clip && clip->css, "converted shimmer parses: " + error);
        if (clip && clip->css) {
            check(clip->css->spec.timing.kind == anim::TimingKind::Steps &&
                      clip->css->spec.timing.steps == 4,
                  "converted shimmer steps timing");
            bool has_per_key = false;
            for (const auto& kf : clip->css->keyframes) {
                if (kf.timing) has_per_key = true;
            }
            check(has_per_key, "converter keeps per-keyframe timing function");
        }
    }

    const std::string ripple_css = R"css(
      @keyframes ripple {
        from { opacity: 0.8; border-radius: 10px; box-shadow: 0 0 0 0 rgba(242,242,242,0.5); }
        to { opacity: 0; border-radius: 32px; box-shadow: 0 0 0 16px rgba(242,242,242,0); }
      }
      .r { animation: ripple 600ms cubic-bezier(0.16, 1, 0.3, 1) both; }
    )css";
    anim::CssParseOptions r_opts;
    r_opts.id = "global/css/ripple_converted";
    auto rres = anim::css_to_clip_json(ripple_css, r_opts);
    check(rres.ok, "converter ripple ok");
    if (rres.ok) {
        std::string error;
        auto clip = anim::parse_clip(rres.json, &error);
        check(clip && clip->css, "converted ripple parses: " + error);
        if (clip && clip->css) {
            Style base;
            const Style mid = sample_style(clip->css.get(), 300.0, base);
            check(mid.radius.tl > 10.0f && mid.radius.tl < 32.0f, "converted ripple mid radius");
            check(mid.shadows.count == 1 && mid.shadows.layers[0].spread > 0.0f,
                  "converted ripple shadow spread mid");
        }
    }

    // Errors and warnings paths.
    auto no_frames = anim::css_to_clip_json(".x { animation: x 1s linear; }");
    check(!no_frames.ok && !no_frames.error.empty(), "converter rejects CSS without keyframes");
    auto no_anim = anim::css_to_clip_json("@keyframes x { from { opacity: 0; } to { opacity: 1; } }");
    check(!no_anim.ok && !no_anim.error.empty(), "converter rejects CSS without animation");
    auto mismatch = anim::css_to_clip_json(
        "@keyframes real { from { opacity: 0; } to { opacity: 1; } } .x { animation: other 1s linear; }");
    check(mismatch.ok, "converter falls back to defined keyframes");
    if (mismatch.ok) {
        bool warned = false;
        for (const auto& w : mismatch.warnings) {
            if (w.find("other") != std::string::npos) warned = true;
        }
        check(warned, "converter warns about mismatched animation name");
    }
    anim::CssParseOptions explicit_opts;
    explicit_opts.animation = "x 300ms steps(3, end) 50ms reverse both paused";
    explicit_opts.keyframes_name = "x";
    auto explicit_res = anim::css_to_clip_json(
        "@keyframes x { from { opacity: 0; } to { opacity: 1; } }", explicit_opts);
    check(explicit_res.ok, "converter accepts explicit animation option");
    if (explicit_res.ok) {
        std::string error;
        auto clip = anim::parse_clip(explicit_res.json, &error);
        check(clip && clip->css && near(float(clip->css->spec.delay_ms), 50.0f) &&
                  clip->css->spec.timing.kind == anim::TimingKind::Steps &&
                  clip->css->spec.direction == anim::AnimationDirection::Reverse &&
                  clip->css->spec.fill == anim::FillMode::Both &&
                  clip->css->spec.play_state == anim::PlayState::Paused,
              "converter explicit animation fields");
    }
}

void test_converter_phase2() {
    const std::string css = R"css(
      @keyframes cardMorph {
        from {
          width: 64px;
          height: auto;
          transform: perspective(600px) rotateY(0deg);
          filter: brightness(0.8) blur(1px);
          clip-path: inset(10% 10% 10% 10%);
        }
        to {
          width: 160px;
          height: 120px;
          transform: perspective(600px) rotateY(40deg) translateZ(10px);
          filter: brightness(1.2) saturate(1.4) blur(2px);
          clip-path: circle(45% at 50% 50%);
          background-image: linear-gradient(90deg, #111 0%, #eee 100%);
        }
      }
      .card {
        animation: cardMorph 900ms ease-in-out both;
        animation-timeline: scroll(nearest block);
        animation-range: entry 0% exit 100%;
        interpolate-size: allow-keywords;
      }
    )css";
    anim::CssParseOptions opts;
    opts.id = "global/css/phase2_converted";
    opts.trigger = "manual";
    auto res = anim::css_to_clip_json(css, opts);
    check(res.ok, "phase2 converter ok: " + res.error);
    if (!res.ok) return;
    std::string error;
    auto clip = anim::parse_clip(res.json, &error);
    check(clip && clip->css, "phase2 converted clip parses: " + error);
    if (clip && clip->css) {
        check(clip->css->spec.timeline.type == anim::TimelineType::Scroll,
              "phase2 converted timeline scroll");
        check(clip->css->spec.allow_keywords, "phase2 converted interpolate-size");
        check(clip->css->valid(), "phase2 converted data valid");
        Style base;
        const Style mid = sample_style(clip->css.get(), 450.0, base);
        check(mid.filter.count >= 2, "phase2 converted filter chain count");
        check(mid.clip_path.kind == ClipPathKind::Circle ||
                  mid.clip_path.kind == ClipPathKind::Inset,
              "phase2 converted clip-path kind");
    }
}

void test_embedded_and_runtime() {
    std::map<std::string, const anim::Clip*, std::less<>> by_id;
    size_t css_count = 0;
    size_t v1_count = 0;
    size_t embedded_count = 0;
    for (const anim::SourceJson& source : anim::embedded_clips()) {
        ++embedded_count;
        std::string error;
        auto clip = anim::parse_clip(source.json, &error);
        if (!clip) {
            std::printf("FAIL: embedded %s: %s\n", source.path, error.c_str());
            ++g_failures;
            continue;
        }
        check(by_id.emplace(clip->id, nullptr).second,
              ("unique embedded id " + clip->id).c_str());
        check(!clip->description.empty(), ("description " + clip->id).c_str());
        check(!clip->inspiration.empty(), ("inspiration " + clip->id).c_str());
        check(!clip->trigger.empty(), ("trigger " + clip->id).c_str());
        if (clip->is_css()) {
            ++css_count;
            if (clip->scope == "global") {
                check(clip->target == "*",
                      ("global css example target " + clip->id).c_str());
            } else {
                check(clip->allows(clip->scope),
                      ("component css clip allows its scope " + clip->id).c_str());
            }
            check(clip->css->valid(), ("css data valid " + clip->id).c_str());
            check(!clip->css->properties().empty(), ("css properties " + clip->id).c_str());
            check(clip->paints_motion(), ("css clip paints " + clip->id).c_str());
        } else {
            ++v1_count;
            check(clip->duration > 0.0f, ("v1 duration " + clip->id).c_str());
            check(!clip->channels.empty(), ("v1 channels " + clip->id).c_str());
        }
    }
    check(embedded_count >= 96, "embedded clips include v1 + 17 CSS examples");
    check(v1_count == 79, "79 legacy v1 clips still parse without regressions");
    check(css_count >= 17, "at least 17 schema v2 CSS clips embedded");

    // Runtime: Anim still loads every embedded clip (v1 and v2).
    double fake = 100.0;
    Anim anim;
    anim.set_clock([&fake] { return fake; });
    anim.set_live(true);
    const auto loaded = anim.clips();
    check(loaded.size() == embedded_count, "runtime loads v1+v2 clips");
    for (const anim::Clip* clip : loaded) {
        check(anim.clip(clip->id) != nullptr, ("runtime lookup " + clip->id).c_str());
    }

    // v1 compatibility: legacy clip channels and eased values unchanged.
    const anim::Clip* lift = anim.clip("global/feedback/lift");
    check(lift && !lift->is_css(), "legacy lift clip still present");
    if (lift) {
        check_near(lift->duration, 0.18f, "legacy lift duration", 0.002f);
        check_near(lift->sample("offset_y", 1.0f), -8.0f, "legacy lift offset_y final");
        check_near(lift->sample("scale", 1.0f), 1.03f, "legacy lift scale final");
        check_near(lift->eased(0.5f), 0.875f, "legacy lift eased", 0.03f);
    }

    // Runtime CSS playback with fake clock, timing override and active().
    anim.begin_build();
    AnimStep step = anim.play_css("gallery_test", "css", "global/css/fade_in_up", 0.0,
                                  nullptr, false, false);
    check(!step.key().empty() && step.is_css(), "play_css creates a CSS player");
    check(step.css_apply(), "play_css fill both applies before delay");
    check(!anim.active(), "play_css not active during delay");
    fake += 0.2; // 80 ms delay + 120 ms active
    AnimStep mid = anim.sample(step.key());
    check_near(float(mid.css_local_ms()), 200.0f, "play_css local time", 0.5f);
    check(mid.playing() && mid.css_apply(), "play_css active mid-flight");
    check(anim.active(), "play_css active() true while running (paint_only=false)");
    if (mid.clip() && mid.clip()->css) {
        anim::CssLayer layer{mid.clip()->css.get(), mid.css_local_ms(), mid.css_loop(),
                             mid.css_spec().get()};
        Style base;
        const Style painted = anim::apply_css_layers(std::span<const anim::CssLayer>(&layer, 1), base).style;
        check(painted.opacity > 0.0f && painted.opacity <= 1.0f, "play_css sample paints opacity");
    }
    fake += 1.0;
    AnimStep done = anim.sample(step.key());
    check(!done.playing() && done.css_apply(), "play_css fill both holds after finish");
    check(!anim.active(), "play_css active() false after finish");

    // Timing override: linear 1000 ms seeked to 500 ms gives progress 0.5.
    anim::AnimationSpec override_spec;
    override_spec.duration_ms = 1000.0;
    override_spec.timing = anim::TimingFunction::linear();
    override_spec.fill = anim::FillMode::Both;
    anim.begin_build();
    AnimStep seek = anim.play_css("gallery_test", "css_override", "global/css/fade_in_up",
                                  500.0, &override_spec, false, true);
    check_near(seek.t(), 0.5f, "play_css timing override + seek", 0.01f);
    check_near(float(seek.css_local_ms()), 500.0f, "play_css seek local ms", 0.5f);
    check(seek.css_spec() != nullptr, "play_css exposes timing override to layers");

    // Paused override freezes local time.
    override_spec.play_state = anim::PlayState::Paused;
    anim.begin_build();
    AnimStep paused = anim.play_css("gallery_test", "css_paused", "global/css/fade_in_up",
                                    250.0, &override_spec, false, true);
    const double paused_local = paused.css_local_ms();
    fake += 1.5;
    AnimStep still = anim.sample(paused.key());
    check_near(float(still.css_local_ms()), float(paused_local), "paused CSS local time frozen", 0.01f);
    check_near(still.t(), 0.25f, "paused CSS progress frozen", 0.01f);
    check(!still.playing(), "paused CSS player is not playing");

    // Infinite CSS loop keeps playing.
    anim.begin_build();
    AnimStep loop_step = anim.play_css("gallery_test", "css_loop", "global/css/pulse_soft",
                                       0.0, nullptr, true, true);
    fake += 1.0;
    AnimStep loop_mid = anim.sample(loop_step.key());
    check(loop_mid.playing() && loop_mid.css_apply(), "infinite CSS loop keeps playing");
    fake += 10.0;
    AnimStep loop_late = anim.sample(loop_step.key());
    check(loop_late.playing() && loop_late.css_apply(), "infinite CSS loop wraps forever");

    // Target-driven CSS player (motion helper path) starts off, turns on/off.
    anim.begin_build();
    AnimStep motion = anim.motion("gallery_test", "css_motion", "global/css/additive_lift");
    check(!motion.key().empty() && !motion.css_apply(), "motion CSS starts inactive");
    anim.set_target(motion.key(), 1.0f);
    fake += 0.12;
    AnimStep on = anim.sample(motion.key());
    check(on.css_apply() && on.playing(), "motion CSS runs after target 1");
    check_near(float(on.css_local_ms()), 120.0f, "motion CSS local ms", 1.0f);
    anim.set_target(motion.key(), 0.0f);
    AnimStep off = anim.sample(motion.key());
    check(!off.css_apply(), "motion CSS off after target 0");

    // scope guard on play_css.
    anim.begin_build();
    AnimStep foreign = anim.play_css("checkbox", "css", "global/css/fade_in_up");
    // global clips allow every component; a scoped v1 clip is rejected as non-CSS.
    check(foreign.is_css(), "global CSS clip allowed for any component");

    // Embedded CSS clips sample finite values at several phases.
    Style base;
    for (const anim::Clip* clip : loaded) {
        if (!clip->is_css()) continue;
        for (double local : {0.0, clip->css->spec.duration_ms * 0.5,
                             clip->css->spec.duration_ms}) {
            const Style out = sample_style(clip->css.get(), local, base);
            check(std::isfinite(out.opacity) && std::isfinite(out.anim_offset_x) &&
                      std::isfinite(out.anim_offset_y) &&
                      std::isfinite(out.anim_translate_pct_x) &&
                      std::isfinite(out.anim_scale_x) && std::isfinite(out.anim_scale_y) &&
                      std::isfinite(out.anim_rotate_deg) && std::isfinite(out.anim_skew_x_deg),
                  ("embedded css sample finite " + clip->id).c_str());
        }
    }

    // Catalog documentation lists every embedded clip id.
    const std::string catalog = read_file(std::string(BAMBOO_SOURCE_DIR) +
                                          "/docs/en/guides/animations-catalog.md");
    check(!catalog.empty(), "catalog doc exists");
    for (const anim::Clip* clip : loaded) {
        if (catalog.find(clip->id) == std::string::npos) {
            std::printf("FAIL: catalog missing clip %s\n", clip->id.c_str());
            ++g_failures;
        }
    }
}

void test_element_transition() {
    TestUi ui;
    Frame frame;
    frame.begin(600.0f, 400.0f, 1);
    detail::set_frame(&frame);
    Element a = div();
    a.transition("opacity 200ms ease, transform 300ms cubic-bezier(0.2, 0, 0, 1) 50ms");
    Node& na = frame.node(a.id());
    check(na.transitions != nullptr && na.transitions->specs.size() == 2,
          "Element::transition parses into node transition list");
    Element b = div();
    b.transition("not a transition ???");
    check(frame.node(b.id()).transitions == nullptr,
          "Element::transition leaves invalid CSS opt-out");
    detail::set_frame(nullptr);
}

} // namespace

int main() {
    test_timing();
    test_properties();
    test_keyframes_and_effects();
    test_transitions();
    test_converter();
    test_converter_phase2();
    test_embedded_and_runtime();
    test_element_transition();
    if (g_failures == 0) {
        std::printf("css anim tests: all checks passed\n");
        return 0;
    }
    std::printf("css anim tests: %d failure(s)\n", g_failures);
    return 1;
}
