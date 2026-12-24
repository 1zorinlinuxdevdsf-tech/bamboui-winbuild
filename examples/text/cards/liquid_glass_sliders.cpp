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

// Liquid glass sliders, as on liquidglass.onemorethink.dev:
// 1 · RangeSlider ("Brightness"): at rest the thumb is a flat white pill; held,
//     it opens into a wide clear lens that bends the blue fill and the grey
//     track under it (REST 132x68 -> LENS 245x120 design units, refraction 37).
// 2 · Slide to explore (GlassSlideToConfirm, xl): a round thumb of frosted
//     white glass that clears as it is held (refraction up to 37 x OPTICS,
//     magnify 0.12, swell 12 %); let go early and it springs back, reach the
//     end and it confirms.
// The glass is the same Style effect as everywhere: these are plain divs with
// pointer handlers, and the press is a spring stepped on the host's timers.

#include "cards.hpp"

#include <bamboo/components/icon/IconApi.hpp>

#include <node_modules/@proicons/react>

#include <algorithm>
#include <cmath>
#include <functional>
#include <memory>
#include <string>

using namespace bamboo;
using namespace bamboo::icons::proicons;

namespace text_example {
namespace {

float lerp(float a, float b, float t) { return a + (b - a) * t; }

// Moves the state value `key` towards `target` one display frame at a time,
// as the kit's springs do (an exponential approach at `rate` per second). A
// newer call for the same key takes over from the one in flight.
void animate(Ui& ui, const std::string& key, float target, float rate) {
    const std::string gen_key = key + "#gen";
    const int gen = ui.state().get_int(gen_key, 0) + 1;
    ui.state().set_int(gen_key, gen);
    auto tick = std::make_shared<std::function<void()>>();
    *tick = [&ui, key, gen_key, gen, target, rate, tick]() {
        if (ui.state().get_int(gen_key, 0) != gen) return;
        const float v = ui.state().get_float(key, 0.0f);
        const float next = v + (target - v) * std::min(1.0f, rate / 60.0f);
        if (std::fabs(next - target) < 0.002f) {
            ui.state().set_float(key, target);
            return;
        }
        ui.state().set_float(key, next);
        ui.schedule_after(1.0f / 60.0f, *tick);
    };
    ui.schedule_after(0.0f, *tick);
}

// ── RangeSlider ─────────────────────────────────────────────────────────────
constexpr float kRangeW = 268.0f;   // track length
constexpr float kRangeHit = 48.0f;  // pointer area height
constexpr float kRangeTrack = 12.0f; // md track
constexpr float kRestW = 47.0f, kRestH = 24.0f;  // REST 132x68, scaled
constexpr float kLensW = 87.0f, kLensH = 43.0f;  // LENS 245x120, same scale

Element range_slider(Ui& ui) {
    const float value = ui.state().get_float("glass_range", 40.0f);
    const float press = ui.state().get_float("glass_range_press", 0.0f);
    const float t = value / 100.0f;

    Element box = div().flex_col().gap(10.0f).w(pct(100.0f));
    // Chrome labels: no selection and no I-beam over them.
    Element header = div().flex().items_center().justify_between().w(pct(100.0f))
                         .disable_cursor(Cursor::IBeam);
    header.child(bamboo::text("Brightness").text_size(13.0f).font_weight(FontWeight::SemiBold)
                     .text_color(rgb(0x171717)));
    header.child(bamboo::text(std::to_string(int(std::lround(value)))).text_size(13.0f)
                     .text_color(rgb(0x6B6B70)));
    box.child(header);

    Element row = div().flex().items_center().gap(10.0f).w(pct(100.0f));
    row.child(icon::set(moon).size(16.0f).color("#6B6B70"));

    // The pointer area: a focusable surface, so press, move and release all
    // come here (local px) even while the pointer leaves it.
    Element area = div()
                       .w(px(kRangeW))
                       .h(px(kRangeHit))
                       .key("glass_range_area")
                       .focusable()
                       .cursor(Cursor::Hand); // a grab handle, not an I-beam
    const auto set_from = [&ui](float x) {
        const float v = std::clamp(x / kRangeW, 0.0f, 1.0f) * 100.0f;
        ui.state().set_float("glass_range", std::round(v));
    };
    area.on_pointer_down([&ui, set_from](float x, float) {
        set_from(x);
        animate(ui, "glass_range_press", 1.0f, 18.0f);
    });
    area.on_pointer_move([set_from](float x, float) { set_from(x); });
    area.on_pointer_up([&ui](float, float) { animate(ui, "glass_range_press", 0.0f, 14.0f); });

    const float track_y = (kRangeHit - kRangeTrack) * 0.5f;
    area.child(div().absolute().left(0.0f).top(track_y).w(px(kRangeW)).h(px(kRangeTrack))
                   .rounded(kRangeTrack * 0.5f).bg(rgb(0xC6C6C9)));
    area.child(div().absolute().left(0.0f).top(track_y).w(px(std::max(kRangeTrack, t * kRangeW)))
                   .h(px(kRangeTrack)).rounded(kRangeTrack * 0.5f).bg(rgb(0x0A84FF)));

    // The thumb: REST pill -> LENS while held. Clear glass bends the track;
    // at rest the white cover (frost 1) makes it a flat pill.
    const float tw = lerp(kRestW, kLensW, press);
    const float th = lerp(kRestH, kLensH, press);
    LiquidGlass glass;
    glass.tint = 1.0f - press;
    glass.tint_color = colors::white;
    glass.refraction = (37.0f / 44.0f) * press;
    glass.dispersion = 0.12f;
    glass.magnify = 0.0f;
    glass.shadow = lerp(0.55f, 1.0f, press);
    glass.cursor_light = false;
    area.child(div()
                   .absolute()
                   .left(t * kRangeW - tw * 0.5f)
                   .top((kRangeHit - th) * 0.5f)
                   .w(px(tw))
                   .h(px(th))
                   .rounded(th * 0.5f)
                   .liquid_glass(glass));
    row.child(area);
    row.child(icon::set(brightness).size(16.0f).color("#6B6B70"));
    box.child(row);
    return box;
}

// ── Slide to explore ───────────────────────────────────────────────────────
constexpr float kSlideW = 346.0f;
constexpr float kSlideH = 80.0f;
constexpr float kInset = 4.0f;
constexpr float kThumb = kSlideH - 2.0f * kInset;
constexpr float kOptics = (80.0f * 1.35f) / 120.0f; // OPTION_UNITS * 1.35 / 120

Element slide_to_explore(Ui& ui) {
    const float pos = ui.state().get_float("glass_slide", 0.0f);
    const float press = ui.state().get_float("glass_slide_press", 0.0f);
    const bool done = ui.state().get_bool("glass_slide_done", false);
    const float travel = kSlideW - 2.0f * kInset - kThumb;

    Element track = div()
                        .w(px(kSlideW))
                        .h(px(kSlideH))
                        .rounded(kSlideH * 0.5f)
                        .bg(rgb(0xDCDCE0))
                        .key("glass_slide_track")
                        .focusable()
                        .cursor(Cursor::Hand); // the label under the thumb is not text to select

    const float label_alpha = done ? 1.0f : std::clamp(1.0f - pos * 1.6f, 0.0f, 1.0f);
    Element label = bamboo::text(done ? "Explored" : "Slide to explore")
                        .text_size(18.0f)
                        .font_weight(FontWeight::Medium)
                        .text_color(done ? rgb(0x171717)
                                         : rgba(0x8E8E93, uint8_t(255.0f * label_alpha)));
    track.child(div().absolute().left(kThumb).top(0.0f).w(px(kSlideW - kThumb)).h(px(kSlideH))
                    .flex().items_center().justify_center().child(label));

    // Where the press landed on the thumb, so the thumb follows the finger
    // instead of jumping its centre under it.
    track.on_pointer_down([&ui, travel, done](float x, float) {
        if (done) {
            ui.state().set_bool("glass_slide_done", false);
            animate(ui, "glass_slide", 0.0f, 10.0f);
            return;
        }
        const float at = ui.state().get_float("glass_slide", 0.0f) * travel + kInset;
        ui.state().set_float("glass_slide_grab", x - at);
        animate(ui, "glass_slide_press", 1.0f, 18.0f);
    });
    track.on_pointer_move([&ui, travel](float x, float) {
        if (ui.state().get_float("glass_slide_press", 0.0f) <= 0.0f) return;
        if (ui.state().get_bool("glass_slide_done", false)) return;
        const float grab = ui.state().get_float("glass_slide_grab", kThumb * 0.5f);
        const float p = std::clamp((x - grab - kInset) / travel, 0.0f, 1.0f);
        // Kill any spring still running on the position: the finger owns it.
        ui.state().set_int("glass_slide#gen", ui.state().get_int("glass_slide#gen", 0) + 1);
        ui.state().set_float("glass_slide", p);
        if (p >= 1.0f) ui.state().set_bool("glass_slide_done", true);
    });
    track.on_pointer_up([&ui](float, float) {
        animate(ui, "glass_slide_press", 0.0f, 12.0f);
        if (ui.state().get_bool("glass_slide_done", false)) {
            animate(ui, "glass_slide", 1.0f, 16.0f);
        } else if (ui.state().get_float("glass_slide", 0.0f) >= 0.9f) {
            ui.state().set_bool("glass_slide_done", true);
            animate(ui, "glass_slide", 1.0f, 16.0f);
        } else {
            animate(ui, "glass_slide", 0.0f, 9.0f); // springs back
        }
    });

    // The thumb: frosted white glass at rest (frost = 1 - press), clear and
    // swollen while held, as GlassSlideToConfirm builds its lens.
    const float swell = 1.0f + 0.12f * press;
    const float d = kThumb * swell;
    const float cx = kInset + pos * travel + kThumb * 0.5f;
    LiquidGlass glass;
    glass.tint = 1.0f - press;
    glass.tint_color = colors::white;
    glass.refraction = (lerp(6.0f, 37.0f, press) * kOptics * lerp(0.06f, 1.0f, press)) / 44.0f;
    glass.magnify = 0.12f * press;
    glass.dispersion = 0.12f * press;
    glass.shadow = lerp(0.55f, 1.0f, press);
    Element thumb = div()
                        .absolute()
                        .left(cx - d * 0.5f)
                        .top((kSlideH - d) * 0.5f)
                        .w(px(d))
                        .h(px(d))
                        .rounded(d * 0.5f)
                        .flex()
                        .items_center()
                        .justify_center()
                        .liquid_glass(glass);
    thumb.child(icon::set(done ? checkmark : chevron_right).size(26.0f).color("#171717"));
    track.child(thumb);
    return track;
}

} // namespace

Element liquid_glass_sliders_card(Ui& ui) {
    const Theme& t = ui.theme();
    Element card = card_surface(t);
    card.child(caption(ui, t, "Liquid glass · sliders de la web (RangeSlider y Slide to explore)"));
    Element stage = div()
                        .w(pct(100.0f))
                        .rounded(14.0f)
                        .bg(rgb(0xEBEBED))
                        .p(16.0f)
                        .flex_col()
                        .items_center()
                        .gap(28.0f);
    stage.child(range_slider(ui));
    stage.child(slide_to_explore(ui));
    card.child(stage);
    return card;
}

} // namespace text_example