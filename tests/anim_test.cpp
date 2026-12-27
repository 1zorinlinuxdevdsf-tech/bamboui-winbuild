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

// Animation system tests: every embedded clip parses, ids are unique, the
// component manifests only reference existing clips, every clip reproduces on
// the deterministic runtime (fake clock), the easing vocabulary is sound, the
// headless path lands on final values and the catalog documents every clip.

#include <bamboo/anim/AnimClip.hpp>
#include <bamboo/anim/Motion.hpp>
#include <bamboo/anim/anim.hpp>
#include <bamboo/component/registry.hpp>
#include <bamboo/core/app.hpp>
#include <bamboo/core/frame.hpp>
#include <bamboo/ui/element.hpp>
#include <bamboo/ui/theme.hpp>

#include "anim/library.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <map>
#include <set>
#include <sstream>
#include <string>
#include <string_view>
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

bool near(float a, float b, float eps = 1e-3f) { return std::fabs(a - b) <= eps; }

void check_near(float a, float b, const char* what, float eps = 1e-3f) {
    if (!near(a, b, eps)) {
        ++g_failures;
        std::printf("FAIL: %s (got %.4f, expected %.4f)\n", what, a, b);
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
    void request_repaint() override { ++repaints; }
    void show_overlay(std::string, const Props&, float, float) override {}
    void hide_overlay() override {}

    int repaints = 0;

private:
    Theme m_theme;
    ComponentRegistry m_registry;
};

const std::set<std::string, std::less<>>& baseline_ids() {
    static const std::set<std::string, std::less<>> ids = {
        "checkbox/state/check",
        "code_editor/state/caret",
        "code_editor/state/caret_line",
        "global/feedback/hover",
        "global/feedback/lift",
        "global/lab/drift",
        "global/lab/drift_small",
        "global/state/thinking",
        "global/state/thinking_dots",
        "resize/feedback/hover",
        "resize/feedback/press",
        "resize/feedback/press-capsule",
        "switch/state/thumb",
    };
    return ids;
}

float eased_at(const std::string& ease, float u) {
    const std::string json =
        "{\"schema\":1,\"id\":\"test/feedback/ease\",\"scope\":\"test\","
        "\"target\":\"*\",\"role\":\"feedback\",\"trigger\":\"manual\","
        "\"description\":\"ease probe\",\"tick_rate\":2000,\"keys\":["
        "{\"at\":0,\"values\":{\"t\":0}},"
        "{\"at\":1000,\"values\":{\"t\":1},\"ease\":\"" + ease + "\"}]}";
    std::string error;
    auto clip = anim::parse_clip(json, &error);
    if (!clip) {
        std::printf("FAIL: parse ease probe '%s': %s\n", ease.c_str(), error.c_str());
        ++g_failures;
        return -999.0f;
    }
    return clip->eased(u);
}

void test_easings() {
    check_near(eased_at("linear", 0.25f), 0.25f, "linear(0.25)");
    check_near(eased_at("in_quad", 0.5f), 0.25f, "in_quad(0.5)");
    check_near(eased_at("out_quad", 0.5f), 0.75f, "out_quad(0.5)");
    check_near(eased_at("in_out_quad", 0.25f), 0.125f, "in_out_quad(0.25)");
    check_near(eased_at("in_cubic", 0.5f), 0.125f, "in_cubic(0.5)");
    check_near(eased_at("out_cubic", 0.5f), 0.875f, "out_cubic(0.5)");
    check_near(eased_at("in_out_cubic", 0.25f), 0.0625f, "in_out_cubic(0.25)");
    check_near(eased_at("in_quart", 0.5f), 0.0625f, "in_quart(0.5)");
    check_near(eased_at("out_quart", 0.5f), 0.9375f, "out_quart(0.5)");
    check_near(eased_at("in_out_quart", 0.25f), 0.03125f, "in_out_quart(0.25)");
    check_near(eased_at("in_quint", 0.5f), 0.03125f, "in_quint(0.5)");
    check_near(eased_at("out_quint", 0.5f), 0.96875f, "out_quint(0.5)");
    check_near(eased_at("in_out_quint", 0.25f), 0.015625f, "in_out_quint(0.25)");

    check_near(eased_at("in_sine", 0.5f), 0.292893f, "in_sine(0.5)", 2e-3f);
    check_near(eased_at("out_sine", 0.5f), 0.707107f, "out_sine(0.5)", 2e-3f);
    check_near(eased_at("in_out_sine", 0.5f), 0.5f, "in_out_sine(0.5)");
    check_near(eased_at("in_expo", 0.5f), 0.03125f, "in_expo(0.5)");
    check_near(eased_at("out_expo", 0.5f), 0.96875f, "out_expo(0.5)");
    check_near(eased_at("in_out_expo", 0.5f), 0.5f, "in_out_expo(0.5)");
    check_near(eased_at("in_circ", 0.5f), 0.133975f, "in_circ(0.5)");
    check_near(eased_at("out_circ", 0.5f), 0.866025f, "out_circ(0.5)");
    check_near(eased_at("in_out_circ", 0.5f), 0.5f, "in_out_circ(0.5)");

    const std::vector<std::string> names = {
        "linear", "in_quad", "out_quad", "in_out_quad", "in_cubic", "out_cubic",
        "in_out_cubic", "in_quart", "out_quart", "in_out_quart", "in_quint",
        "out_quint", "in_out_quint", "in_sine", "out_sine", "in_out_sine",
        "in_expo", "out_expo", "in_out_expo", "in_circ", "out_circ",
        "in_out_circ", "in_back", "out_back", "in_out_back", "in_elastic",
        "out_elastic", "in_out_elastic", "in_bounce", "out_bounce",
        "in_out_bounce", "spring_soft", "spring_snappy", "does_not_exist",
    };
    for (const std::string& name : names) {
        check_near(eased_at(name, 0.0f), 0.0f, ("ease start " + name).c_str(), 2e-3f);
        check_near(eased_at(name, 1.0f), 1.0f, ("ease end " + name).c_str(), 2e-3f);
        float min_v = 1e9f, max_v = -1e9f;
        for (int i = 0; i <= 100; ++i) {
            const float v = eased_at(name, float(i) / 100.0f);
            check(std::isfinite(v), ("ease finite " + name).c_str());
            min_v = std::min(min_v, v);
            max_v = std::max(max_v, v);
        }
        if (name == "out_back" || name == "spring_soft") {
            check(max_v > 1.03f, ("overshoot " + name).c_str());
        }
        if (name == "out_elastic" || name == "in_out_elastic" || name == "in_back" ||
            name == "in_out_back") {
            check(max_v > 1.0001f || min_v < -0.0001f,
                  ("overshoot/undershoot " + name).c_str());
        }
        if (name == "out_bounce" || name == "in_out_bounce") {
            check(min_v >= -1e-4f && max_v <= 1.0001f,
                  ("bounce stays in 0..1 " + name).c_str());
        }
    }
    check_near(eased_at("out_back", 0.5f), 1.0876975f, "out_back(0.5)", 2e-3f);
    check_near(eased_at("in_back", 0.5f), -0.0876975f, "in_back(0.5)", 2e-3f);
    check_near(eased_at("out_bounce", 0.5f), 0.765625f, "out_bounce(0.5)", 2e-3f);
    check_near(eased_at("linear", 0.25f), eased_at("does_not_exist", 0.25f),
               "unknown ease falls back to identity");
}

void test_embedded_clips(Anim& anim, std::vector<const anim::Clip*>& out_clips) {
    std::set<std::string, std::less<>> ids;
    size_t embedded_count = 0;
    for (const anim::SourceJson& source : anim::embedded_clips()) {
        ++embedded_count;
        std::string error;
        auto clip = anim::parse_clip(source.json, &error);
        if (!clip) {
            std::printf("FAIL: embedded clip %s: %s\n", source.path, error.c_str());
            ++g_failures;
            continue;
        }
        check(ids.insert(clip->id).second, ("unique clip id " + clip->id).c_str());
        if (clip->scope != "global") {
            check(clip->target == clip->scope,
                  ("component clip targets its scope " + clip->id).c_str());
        } else {
            check(clip->target == "*", ("global clip targets * " + clip->id).c_str());
        }
        check(!clip->description.empty(), ("clip has description " + clip->id).c_str());
        check(!clip->inspiration.empty(), ("clip has inspiration " + clip->id).c_str());
        check(!clip->trigger.empty(), ("clip has trigger " + clip->id).c_str());
        if (clip->trigger == "loop") {
            check(clip->loop, ("loop trigger is loopable " + clip->id).c_str());
        }
        if (!clip->is_css() &&
            (clip->trigger == "enter" || clip->trigger == "exit" ||
             clip->trigger == "click")) {
            check(clip->direct, ("one-shot pulse/enter/exit is direct " + clip->id).c_str());
        }
        check(clip->duration > 0.0f, ("clip has duration " + clip->id).c_str());
        if (clip->is_css()) {
            check(clip->css && clip->css->valid(), ("css clip valid " + clip->id).c_str());
            check(!clip->css->properties().empty(),
                  ("css clip animates at least one property " + clip->id).c_str());
            continue;
        }
        bool varies = false;
        for (const anim::Channel& channel : clip->channels) {
            const float a = channel.sample(0.0f);
            const float b = channel.sample(0.5f);
            const float c = channel.sample(1.0f);
            check(std::isfinite(a) && std::isfinite(b) && std::isfinite(c),
                  ("channel finite " + clip->id + "/" + channel.name).c_str());
            check(std::fabs(a) < 1000.0f && std::fabs(b) < 1000.0f &&
                      std::fabs(c) < 1000.0f,
                  ("channel bounded " + clip->id + "/" + channel.name).c_str());
            if (std::fabs(a - c) > 1e-4f || std::fabs(a - b) > 1e-4f) varies = true;
        }
        check(varies, ("clip animates at least one channel " + clip->id).c_str());
    }
    check(ids.size() == embedded_count, "embedded clip count matches unique ids");

    out_clips = anim.clips();
    check(out_clips.size() == embedded_count, "runtime loads every embedded clip");

    const auto& baseline = baseline_ids();
    for (const anim::Clip* clip : out_clips) {
        check(anim.clip(clip->id) != nullptr, ("lookup clip " + clip->id).c_str());
    }
    size_t fresh = 0;
    for (const anim::Clip* clip : out_clips) {
        if (!baseline.count(clip->id)) ++fresh;
    }
    std::printf("anim: %zu clips total, %zu baseline, %zu new\n", out_clips.size(),
                baseline.size(), fresh);
    check(fresh >= 50, "at least 50 new clips beyond the 13 baseline clips");
}

void test_manifests(const std::vector<const anim::Clip*>& clips) {
    std::map<std::string, const anim::Clip*, std::less<>> by_id;
    for (const anim::Clip* clip : clips) by_id[clip->id] = clip;

    ComponentRegistry registry;
    load_components(registry);
    const std::vector<std::string> component_ids = registry.ids();
    check(component_ids.size() >= 38, "all React Bits + base components discovered");
    std::set<std::string, std::less<>> referenced;
    for (const std::string& id : component_ids) {
        const Manifest* manifest = registry.manifest(id);
        check(manifest != nullptr, ("manifest parsed " + id).c_str());
        if (!manifest) continue;
        for (const auto& [role, clip_id] : manifest->animations) {
            const auto it = by_id.find(clip_id);
            if (it == by_id.end()) {
                std::printf("FAIL: component %s role %s references missing clip %s\n",
                            id.c_str(), role.c_str(), clip_id.c_str());
                ++g_failures;
                continue;
            }
            referenced.insert(clip_id);
            check(it->second->allows(id),
                  ("clip allows its component " + clip_id + " -> " + id).c_str());
        }
    }
    for (const anim::Clip* clip : clips) {
        if (clip->scope == "global") continue;
        if (!referenced.count(clip->id)) {
            std::printf("FAIL: component clip %s is not bound in any manifest\n",
                        clip->id.c_str());
            ++g_failures;
        }
    }
    std::printf("anim: %zu manifest clip references across %zu components\n",
                referenced.size(), component_ids.size());
}

void test_catalog(const std::vector<const anim::Clip*>& clips) {
    const std::string path = std::string(BAMBOO_SOURCE_DIR) +
                             "/docs/en/guides/animations-catalog.md";
    const std::string doc = read_file(path);
    check(!doc.empty(), "catalog doc exists");
    for (const anim::Clip* clip : clips) {
        if (doc.find(clip->id) == std::string::npos) {
            std::printf("FAIL: catalog doc is missing clip %s\n", clip->id.c_str());
            ++g_failures;
        }
    }
}

void test_playback(const std::vector<const anim::Clip*>& clips) {
    double fake = 100.0;
    Anim anim;
    anim.set_clock([&fake] { return fake; });
    anim.set_live(true);

    for (const anim::Clip* clip : clips) {
        const std::string component = clip->scope == "global" ? "gallery_test" : clip->scope;
        if (clip->loop) {
            anim.begin_build();
            const AnimStep start = anim.motion(component, "loop:" + clip->id, clip->id, true);
            check(!start.key().empty(), ("loop player created " + clip->id).c_str());
            check(start.playing(), ("loop starts playing " + clip->id).c_str());
            fake += double(clip->duration) * 0.5;
            const AnimStep mid = anim.sample(start.key());
            check(mid.playing(), ("loop continues playing " + clip->id).c_str());
            check_near(mid.phase(), 0.5f, ("loop mid phase " + clip->id).c_str(), 0.075f);
            for (const anim::Channel& channel : clip->channels) {
                check(std::isfinite(channel.sample(mid.phase())),
                      ("loop channel finite " + clip->id).c_str());
            }
            fake += double(clip->duration) * 0.6;
            const AnimStep wrap = anim.sample(start.key());
            check(wrap.playing(), ("loop wraps around " + clip->id).c_str());
            continue;
        }
        anim.begin_build();
        const AnimStep from0 = anim.play(component, "play", clip->id, 0.0f);
        check(!from0.key().empty(), ("play player created " + clip->id).c_str());
        if (clip->is_css() && clip->css &&
            clip->css->spec.timeline.type != anim::TimelineType::Time) {
            // Scroll/view timelines are driven by scroll state, not the clock.
            continue;
        }
        anim.begin_build();
        const AnimStep go = anim.play(component, "play", clip->id, 1.0f);
        check(go.key() == from0.key(), ("player key stable across builds " + clip->id).c_str());
        fake += double(clip->duration) * 0.5;
        anim.begin_build();
        const AnimStep mid = anim.play(component, "play", clip->id, 1.0f);
        const bool css_paused = clip->is_css() && clip->css->spec.play_state == anim::PlayState::Paused;
        if (css_paused) {
            check(!mid.playing(), ("paused css clip stays frozen " + clip->id).c_str());
        } else {
            check(mid.playing(), ("clip is active mid-flight " + clip->id).c_str());
        }
        check(std::isfinite(mid.t()), ("clip mid t finite " + clip->id).c_str());
        for (const anim::Channel& channel : clip->channels) {
            check(std::isfinite(channel.sample(mid.phase())),
                  ("mid channel finite " + clip->id).c_str());
        }
        fake += double(clip->duration) * 0.55;
        if (clip->is_css() && clip->css->spec.delay_ms > 0.0) {
            fake += clip->css->spec.delay_ms / 1000.0 + 0.01;
        }
        anim.begin_build();
        const AnimStep end = anim.play(component, "play", clip->id, 1.0f);
        check(!end.playing(), ("clip settles at end " + clip->id).c_str());
        if (!clip->is_css()) {
            check_near(end.phase(), 1.0f, ("clip end phase " + clip->id).c_str());
            check_near(end.t(), 1.0f, ("clip end t " + clip->id).c_str());
        } else {
            check(std::isfinite(end.phase()) && std::isfinite(end.t()),
                  ("css clip end finite " + clip->id).c_str());
        }
    }
}

void test_headless_and_wiring() {
    TestUi ui;
    load_components(ui.components());
    Frame frame;
    frame.begin(1000.0f, 700.0f, 1);
    detail::set_frame(&frame);

    check(!ui.anim().live(), "fresh Ui starts with animations inert");
    check_near(ui.anim().step("switch", "state", 0.75f).t(), 0.75f,
               "headless step lands on target");
    check_near(ui.anim().play("button", "feedback", "global/enter/pop_in", 0.6f).t(), 0.6f,
               "headless play lands on target");
    const AnimStep inert = ui.anim().motion("button", "feedback", "global/enter/pop_in");
    check(inert.key().empty(), "headless motion returns no player key");
    check_near(inert.t(), 0.0f, "headless motion stays at rest");

    Element sw = ui.components().create("switch", ui, Props{}.set("checked", true));
    Element cb = ui.components().create("checkbox", ui, Props{}.set("checked", true));
    check(sw.valid() && cb.valid(), "components build headless through the registry");

    detail::set_frame(nullptr);

    // Live: generic manifest wiring + deterministic hover interpolation.
    TestUi live_ui;
    load_components(live_ui.components());
    double fake = 10.0;
    live_ui.anim().set_clock([&fake] { return fake; });
    live_ui.anim().set_live(true);
    Frame live_frame;
    live_frame.begin(1000.0f, 700.0f, 1);
    detail::set_frame(&live_frame);

    const double hover_start = fake;
    Element button = live_ui.components().create(
        "button", live_ui, Props{}.set("value", "Hola"));
    check(button.valid(), "button builds live through the registry");
    const Node& bn = live_frame.node(button.id());
    check(bn.hover_clip.empty() && bn.motion_key.empty() &&
              bn.motion_press_key.empty() && bn.motion_click_key.empty() &&
              !bn.motion_on_click,
          "manifest animations are not wired automatically on component creation");

    fake += 0.07;
    const float mixed = live_ui.anim().mix("button", "global/transition/hover_soft",
                                          0.0f, 1.0f, hover_start);
    check(mixed > 0.8f && mixed < 0.95f,
          "hover clip interpolates halfway through (out_cubic)");

    // Scope guard: a button-owned clip rejected for checkbox falls to target.
    check_near(live_ui.anim().mix("checkbox", "button/feedback/hover_nudge",
                                  0.0f, 1.0f, hover_start),
               1.0f, "scope guard rejects foreign clip");

    // Text and inputs stay still until the host asks for a clip through the
    // animation API; manifest roles are data, not automatic triggers.
    Element input = live_ui.components().create(
        "input", live_ui,
        Props{}.set("name", "wiring_input").set("value", "").set("placeholder", "x"));
    check(input.valid(), "input builds live through the registry");
    const Node& in_node = live_frame.node(input.id());
    check(in_node.motion_key.empty() && in_node.motion_alt_key.empty() &&
              !in_node.motion_on_hover,
          "input does not auto-attach hover or enter clips");

    Element label = live_ui.components().create(
        "text", live_ui, Props{}.set("value", "Quiet label").set("size", 13.0));
    check(label.valid(), "text builds live through the registry");
    const Node& label_node = live_frame.node(label.id());
    check(label_node.motion_key.empty() && label_node.motion_alt_key.empty(),
          "text does not auto-start entrance or breathing loops");

    // Explicit opt-in through the public API still works for any manifest role.
    const std::string enter_clip(live_ui.components().animation("text", "enter"));
    check(!enter_clip.empty(), "manifest enter role stays available to callers");
    anim::motion_enter(live_ui, label, "text", "enter", enter_clip);
    const Node& animated_label = live_frame.node(label.id());
    check(!animated_label.motion_key.empty(),
          "explicit motion_enter attaches the clip when the host asks");

    // State clip consumed by slider builder: thumb glides and hover/press wires.
    Element slider = live_ui.components().create(
        "slider", live_ui, Props{}.set("value", 50.0).set("width", 200.0).set("height", 24.0));
    check(slider.valid(), "slider builds live through the registry");
    bool thumb_hover = false;
    bool thumb_press = false;
    const auto scan_slider = [&](auto&& self, NodeId id) -> void {
        const Node& node = live_frame.node(id);
        if (!node.motion_key.empty() && node.motion_on_hover) thumb_hover = true;
        if (!node.motion_press_key.empty() && node.motion_on_press) thumb_press = true;
        for (const NodeId child : node.children) self(self, child);
    };
    scan_slider(scan_slider, slider.id());
    check(thumb_hover && thumb_press, "slider wires thumb hover/press motion");

    detail::set_frame(nullptr);
}

void test_pacing_deadlines() {
    auto run_loop = [](const char* clip_id, int seconds_window, int min_wakes,
                       int max_wakes) {
        Anim anim;
        anim.set_live(true);
        double now = 10.0;
        anim.set_clock([&now] { return now; });
        const AnimStep step = anim.motion("global", "pacing", clip_id, true);
        check(!step.key().empty(), (std::string("pacing player created ") + clip_id).c_str());
        anim.tick();
        check(anim.due(), "first animation tick is due");
        const double t0 = now;
        anim.touch(step.key());
        int wakes = 0;
        for (int i = 0; i < 200; ++i) {
            const double nw = anim.next_wake();
            if (nw <= 0.0 || nw > t0 + double(seconds_window)) break;
            now = nw;
            anim.tick();
            anim.touch(step.key());
            if (anim.due()) ++wakes;
        }
        check(wakes >= min_wakes && wakes <= max_wakes,
              (std::string("pacing wake count ") + clip_id + " = " +
               std::to_string(wakes)).c_str());
        // Stopping the loop leaves the runtime with no wake and no due ticks.
        anim.set_target(step.key(), 0.0f);
        anim.tick();
        anim.tick();
        check(anim.next_wake() <= 0.0 && !anim.due(),
              (std::string("idle after stop ") + clip_id).c_str());
    };
    run_loop("global/css/pulse_soft", 1, 54, 62);          // 60 Hz clip
    run_loop("global/css/backdrop_filter_panel", 1, 26, 32); // paint_hz 30

    // Combined deadlines: two paint-only loops use the earliest deadline and
    // a 30 Hz paint clip does not add extra wakes of its own.
    Anim anim;
    anim.set_live(true);
    double now = 10.0;
    anim.set_clock([&now] { return now; });
    const AnimStep slow = anim.motion("global", "slow", "global/css/backdrop_filter_panel", true);
    const AnimStep fast = anim.motion("global", "fast", "global/css/pulse_soft", true);
    anim.tick();
    anim.touch(slow.key());
    anim.touch(fast.key());
    const double t0 = now;
    int wakes = 0;
    for (int i = 0; i < 200; ++i) {
        const double nw = anim.next_wake();
        if (nw <= 0.0 || nw > t0 + 1.0) break;
        now = nw;
        anim.tick();
        anim.touch(slow.key());
        anim.touch(fast.key());
        if (anim.due()) ++wakes;
    }
    check(wakes >= 54 && wakes <= 62, "combined deadline follows faster 60 Hz loop");
    // restart keeps a looping player active at phase ~0
    const double before = now;
    anim.restart(fast.key());
    anim.tick();
    check(anim.due() && anim.next_wake() > before, "restart wakes a looping player");
    anim.set_target(fast.key(), 0.0f);
    anim.set_target(slow.key(), 0.0f);
    anim.tick();
    anim.tick();
    check(anim.next_wake() <= 0.0 && !anim.due(), "no idle wakes after loops stop");
}

} // namespace

int main() {
    test_easings();
    Anim library_anim;
    std::vector<const anim::Clip*> clips;
    test_embedded_clips(library_anim, clips);
    test_manifests(clips);
    test_catalog(clips);
    test_playback(clips);
    test_headless_and_wiring();
    test_pacing_deadlines();

    if (g_failures == 0) {
        std::printf("anim tests: all checks passed\n");
        return 0;
    }
    std::printf("anim tests: %d failure(s)\n", g_failures);
    return 1;
}
