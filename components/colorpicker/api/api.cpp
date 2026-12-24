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

#include <bamboo/components/colorpicker/ColorPickerApi.hpp>
#include <bamboo/components/colorpicker/ColorPickerLogic.hpp>
#include <bamboo/core/app.hpp>

#include <bamboo/ui/theme.hpp>

#include <algorithm>
#include <cstdio>
#include <string>

namespace bamboo::colorpicker {

namespace {

Color color_from_hex(const std::string& hex) {
    unsigned int r = 128, g = 128, b = 128;
    if (hex.size() == 7 && hex[0] == '#') {
        std::sscanf(hex.c_str(), "#%02x%02x%02x", &r, &g, &b);
    }
    return Color{static_cast<uint8_t>(r), static_cast<uint8_t>(g), static_cast<uint8_t>(b), 255};
}

// Pure hue at full saturation and value: the two ends of the saturation square
// and of every hue ramp stop.
Color hue_color(double h) {
    return color_from_hex(logic::hsv_to_hex(logic::Hsv{h, 1.0, 1.0}));
}

// Eyedropper glyph, inlined so the picker renders the same in any app.
constexpr const char* kDropperSvg =
    "<svg xmlns='http://www.w3.org/2000/svg' width='24' height='24' viewBox='0 0 24 24' "
    "fill='none' stroke='currentColor' stroke-width='2' stroke-linecap='round' "
    "stroke-linejoin='round'><path d='m2 22 1-1h3l9-9'/><path d='M3 21v-3l9-9'/>"
    "<path d='m15 6 3.4-3.4a2.1 2.1 0 1 1 3 3L18 9l.4.4a2.1 2.1 0 1 1-3 3l-3.8-3.8a2.1 "
    "2.1 0 1 1 3-3l.4.4Z'/></svg>";

} // namespace

Element build(Ui& ui, const ColorPickerProps& props) {
    const Theme& t = Theme::current();

    const std::string key = props.state_key.empty() ? "colorpicker" : props.state_key;
    State& state = ui.state();

    // The hex string is what the host reads; hue, saturation and value also
    // live in state so a black or a grey keeps the hue the user picked.
    std::string hex =
        state.get_string(key, logic::is_valid_hex(props.value) ? props.value : "#808080");
    if (!logic::is_valid_hex(hex)) hex = "#808080";

    logic::Hsv hsv{};
    logic::hex_to_hsv(hex, hsv);
    if (const float stored_h = state.get_float(key + ".h", -1.0f); stored_h >= 0.0f) {
        logic::Hsv stored{stored_h, state.get_float(key + ".s", static_cast<float>(hsv.s)),
                          state.get_float(key + ".v", static_cast<float>(hsv.v))};
        // A colour set from outside (a preset, the hex field) wins over the
        // stored channels; otherwise the user's hue survives a trip to black.
        if (logic::hsv_to_hex(stored) == hex) hsv = stored;
    }

    auto commit_hsv = [u = &ui, key](logic::Hsv next) {
        next.h = std::fmod(next.h + 360.0, 360.0);
        next.s = std::clamp(next.s, 0.0, 1.0);
        next.v = std::clamp(next.v, 0.0, 1.0);
        State& s = u->state();
        s.set_float(key + ".h", static_cast<float>(next.h));
        s.set_float(key + ".s", static_cast<float>(next.s));
        s.set_float(key + ".v", static_cast<float>(next.v));
        s.set_string(key, logic::hsv_to_hex(next));
    };

    auto commit_hex = [u = &ui, key](const std::string& value) {
        if (!logic::is_valid_hex(value)) return;
        logic::Hsv next{};
        logic::hex_to_hsv(value, next);
        State& s = u->state();
        s.set_string(key, value);
        s.set_float(key + ".h", static_cast<float>(next.h));
        s.set_float(key + ".s", static_cast<float>(next.s));
        s.set_float(key + ".v", static_cast<float>(next.v));
    };

    const bool compact = props.compact;
    const float w = static_cast<float>(std::max(props.width, compact ? 220 : 240));
    const float pad = compact ? 8.0f : 14.0f;
    const float gap = compact ? 5.0f : 11.0f;
    const float cw = w - pad * 2.0f;
    const float area_h = compact ? 64.0f : 150.0f;
    const float track_h = compact ? 10.0f : 14.0f;
    const float lane_h = compact ? 14.0f : 20.0f; // track plus thumb room
    const float thumb_w = compact ? 6.0f : 8.0f;
    const float handle = compact ? 11.0f : 13.0f;

    // Panel
    Element root = div()
        .flex_col()
        .gap(gap)
        .w(px(w))
        .p(pad)
        .bg(Color{27, 27, 27, 255})
        .border(1.0f, Color{46, 46, 46, 255})
        .rounded(compact ? 8.0f : 12.0f);
    if (!compact) root.shadow_md();

    // ── Saturation / value square ──────────────────────────────────────────
    // Two stacked ramps: the pure hue fading into black downwards, and white
    // fading out to the right. Their blend is the usual SV field, and the whole
    // thing is two instances instead of a grid of cells.
    Element area = div().w(pct(100.0f)).h(px(area_h)).rounded(compact ? 6.0f : 10.0f).clip();
    area.child(div()
                   .absolute()
                   .left(0.0f)
                   .top(0.0f)
                   .size(pct(100.0f), pct(100.0f))
                   .bg_gradient(hue_color(hsv.h), Color{0, 0, 0, 255}, 90.0f));
    area.child(div()
                   .absolute()
                   .left(0.0f)
                   .top(0.0f)
                   .size(pct(100.0f), pct(100.0f))
                   .bg_gradient(Color{255, 255, 255, 255}, Color{255, 255, 255, 0}, 0.0f));

    const float hx = static_cast<float>(hsv.s) * (cw - handle);
    const float hy = static_cast<float>(1.0 - hsv.v) * (area_h - handle);
    area.child(div()
                   .absolute()
                   .left(hx)
                   .top(hy)
                   .w(px(handle))
                   .h(px(handle))
                   .rounded_full()
                   .border(2.0f, Color{255, 255, 255, 255})
                   .bg(colors::transparent)
                   .shadow_sm());

    area.on_drag_xy([commit_hsv, hsv](float x, float y) {
        logic::Hsv next = hsv;
        next.s = x;
        next.v = 1.0 - y;
        commit_hsv(next);
    });
    root.child(area);

    // ── Hue strip ──────────────────────────────────────────────────────────
    // Six segments of adjacent stops, so the ramp is exact but still one node
    // per segment. The thumb sits outside the clipped track.
    Element hue = div().w(pct(100.0f)).h(px(lane_h));
    Element hue_track = div()
                            .absolute()
                            .left(0.0f)
                            .top((lane_h - track_h) * 0.5f)
                            .w(pct(100.0f))
                            .h(px(track_h))
                            .rounded_full()
                            .clip();
    for (int i = 0; i < 6; ++i) {
        const double from = i * 60.0;
        hue_track.child(div()
                            .grow(1.0f)
                            .h(pct(100.0f))
                            .bg_gradient(hue_color(from), hue_color(from + 60.0), 0.0f));
    }
    hue.child(hue_track);
    hue.child(div()
                  .absolute()
                  .left(static_cast<float>(hsv.h / 360.0) * (cw - thumb_w))
                  .top(0.0f)
                  .w(px(thumb_w))
                  .h(px(lane_h))
                  .rounded_full()
                  .bg(Color{250, 250, 250, 255})
                  .border(1.0f, Color{28, 28, 28, 255}));
    hue.on_drag([commit_hsv, hsv](float x) {
        logic::Hsv next = hsv;
        next.h = x * 360.0;
        commit_hsv(next);
    });
    root.child(hue);

    // ── Alpha ramp, only when the host asks for it ─────────────────────────
    if (props.show_alpha) {
        const float alpha = std::clamp(
            state.get_float(key + ".a", static_cast<float>(props.alpha)), 0.0f, 1.0f);
        Color solid = color_from_hex(hex);
        Color clear = solid;
        clear.a = 0;

        Element bar = div().w(pct(100.0f)).h(px(lane_h));
        bar.child(div()
                      .absolute()
                      .left(0.0f)
                      .top((lane_h - track_h) * 0.5f)
                      .w(pct(100.0f))
                      .h(px(track_h))
                      .rounded_full()
                      .bg(Color{38, 38, 38, 255})
                      .clip()
                      .child(div()
                                 .size(pct(100.0f), pct(100.0f))
                                 .bg_gradient(clear, solid, 0.0f)));
        bar.child(div()
                      .absolute()
                      .left(alpha * (cw - thumb_w))
                      .top(0.0f)
                      .w(px(thumb_w))
                      .h(px(lane_h))
                      .rounded_full()
                      .bg(Color{250, 250, 250, 255})
                      .border(1.0f, Color{28, 28, 28, 255}));
        bar.on_drag([u = &ui, key](float x) { u->state().set_float(key + ".a", x); });
        root.child(bar);
    }

    // ── Hex field ──────────────────────────────────────────────────────────
    Element hex_row = div()
                          .flex()
                          .items_center()
                          .gap(compact ? 6.0f : 8.0f)
                          .w(pct(100.0f))
                          .h(px(compact ? 26.0f : 40.0f))
                          .px(compact ? 8.0f : 10.0f)
                          .bg(Color{36, 36, 36, 255})
                          .border(compact ? 1.0f : 1.5f, Color{92, 92, 92, 255})
                          .rounded(compact ? 6.0f : 9.0f);

    Element hash = text("#");
    hash.text_size(compact ? 11.0f : 13.0f).text_color(Color{138, 138, 138, 255});
    hex_row.child(hash);

    const std::string digits = hex.size() == 7 ? hex.substr(1) : hex;
    Element value = text(digits);
    value.editable()
        .text_size(compact ? 11.0f : 13.0f)
        .text_color(t.fg)
        .grow(1.0f)
        .leading(1.2f)
        .line_clamp(1)
        .text_wrap(TextWrap::NoWrap)
        // The edit buffer is keyed by this string, so a new colour gets a
        // fresh buffer: the field always shows the colour in state.
        .key(key + "_hex_" + digits)
        .on_text_change([commit_hex](const std::string& raw) {
            std::string clean;
            clean.reserve(6);
            for (const char c : raw) {
                if (clean.size() >= 6) break;
                const bool digit = (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') ||
                                   (c >= 'A' && c <= 'F');
                if (digit) clean.push_back(static_cast<char>(std::tolower(c)));
            }
            if (clean.size() == 6) commit_hex("#" + clean);
        });
    hex_row.child(value);

    const float dropper_size = compact ? 14.0f : 18.0f;
    Element dropper = div().w(px(dropper_size)).h(px(dropper_size)).shrink(0.0f);
    dropper.icon_svg(kDropperSvg);
    dropper.icon_tint(Color{226, 226, 226, 255});
    hex_row.child(dropper);
    root.child(hex_row);

    // ── Swatches ───────────────────────────────────────────────────────────
    if (props.show_presets) {
        const std::string presets[] = {"#ffffff", "#d4d4d8", "#a1a1aa", "#52525b", "#000000"};
        Element presets_row = div().flex().gap(compact ? 5.0f : 8.0f).w(pct(100.0f));
        for (const std::string& preset : presets) {
            const bool active = preset == hex;
            Element swatch = div()
                                 .grow(1.0f)
                                 .h(px(compact ? 20.0f : 40.0f))
                                 .bg(color_from_hex(preset))
                                 .rounded(compact ? 5.0f : 9.0f)
                                 .border(active ? 2.0f : 1.0f,
                                         active ? Color{236, 236, 236, 255}
                                                : Color{44, 44, 44, 255});
            swatch.on_click([commit_hex, preset]() { commit_hex(preset); });
            presets_row.child(swatch);
        }
        root.child(presets_row);
    }

    return root;
}

} // namespace bamboo::colorpicker