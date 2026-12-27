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

// Slider card: single, range, vertical, ticked/ formatted and styled sliders.

#include "cards.hpp"

#include <bamboo/components/slider/SliderApi.hpp>

#include <string>

using namespace bamboo;

namespace text_example {

Element slider_card(Ui& ui) {
    const Theme& t = ui.theme();
    // Host-owned value: the window keeps it across a reload.
    const float volume = ui.state().get_float("volume", 40.0f);
    const float band_low = ui.state().get_float("band_lower", 20.0f);
    const float band_high = ui.state().get_float("band_upper", 80.0f);

    Element card = card_surface(t);
    card.child(ui.components().create(
        "text", ui,
        Props{}.set("value", "Volumen: " + std::to_string(int(volume))).set("size", 13.0)));

    // Two shapes side by side: the widths and the cube radius are props.
    Element slider_row = div().flex().items_center().gap(12.0f).w(pct(100.0f));
    slider::SliderProps volume_slider;
    volume_slider.value = volume;
    volume_slider.width = 220.0f;
    volume_slider.step = 1.0f;
    volume_slider.state_key = "volume";
    volume_slider.shape = slider::SliderShape::Oval;
    volume_slider.on_change = [&ui](float next) { ui.state().set_float("volume", next); };
    slider_row.child(slider::build(volume_slider));

    slider::SliderProps volume_cube;
    volume_cube.value = volume;
    volume_cube.width = 144.0f;
    volume_cube.step = 1.0f;
    volume_cube.thumb_size = 14.0f;
    volume_cube.state_key = "volume";
    volume_cube.shape = slider::SliderShape::Cube;
    volume_cube.radius = 4.0f;
    volume_cube.on_change = [&ui](float next) { ui.state().set_float("volume", next); };
    slider_row.child(slider::build(volume_cube));
    card.child(slider_row);

    // Range slider with formatted readout, custom ticks and a value bubble.
    slider::SliderProps band;
    band.range = true;
    band.value = band_low;
    band.upper_value = band_high;
    band.min = 0.0f;
    band.max = 100.0f;
    band.step = 5.0f;
    band.min_separation = 5.0f;
    band.state_key = "band";
    band.label = "Rango";
    band.description = "Arrastra cualquiera de los dos tiradores";
    band.show_value = true;
    band.show_value_bubble = true;
    band.show_ticks = true;
    band.show_tick_labels = true;
    band.ticks = {slider::SliderTick{0.0f, "0"}, slider::SliderTick{50.0f, "50"},
                  slider::SliderTick{100.0f, "100"}};
    band.prefix = "";
    band.suffix = "%";
    band.decimals = 0;
    band.reset_value = 20.0f;
    band.reset_upper_value = 80.0f;
    band.inverted = true;
    band.on_range_change = [&ui](float low, float high) {
        ui.state().set_float("band_lower", low);
        ui.state().set_float("band_upper", high);
    };
    band.style.thumb.background = "fg";
    band.style.thumb.hover.border_color = "primary";
    band.style.fill.background_gradient = slider::make_gradient("primary", "success", 0.0f);

    Element band_wrap = div().flex_col().gap(6.0f).w(pct(100.0f));
    band_wrap.child(slider::build(band, ui));
    card.child(band_wrap);

    // Vertical variants share the same signal: oval (circular thumb) and
    // cube (square thumb with a 4 px radius).
    Element vertical_slider_row = div()
                                      .flex()
                                      .justify_center()
                                      .items_center()
                                      .gap(32.0f)
                                      .w(pct(100.0f))
                                      .pt(2.0f)
                                      .grow(1.0f);

    slider::SliderProps vertical_oval;
    vertical_oval.value = volume;
    vertical_oval.width = 28.0f;
    vertical_oval.height = 140.0f;
    vertical_oval.step = 1.0f;
    vertical_oval.state_key = "volume";
    vertical_oval.shape = slider::SliderShape::Oval;
    vertical_oval.orientation = slider::SliderOrientation::Vertical;
    vertical_oval.on_change = [&ui](float next) { ui.state().set_float("volume", next); };
    vertical_slider_row.child(slider::build(vertical_oval));

    slider::SliderProps vertical_cube;
    vertical_cube.value = volume;
    vertical_cube.width = 28.0f;
    vertical_cube.height = 140.0f;
    vertical_cube.step = 1.0f;
    vertical_cube.thumb_size = 14.0f;
    vertical_cube.state_key = "volume";
    vertical_cube.shape = slider::SliderShape::Cube;
    vertical_cube.radius = 4.0f;
    vertical_cube.orientation = slider::SliderOrientation::Vertical;
    vertical_cube.on_change = [&ui](float next) { ui.state().set_float("volume", next); };
    vertical_slider_row.child(slider::build(vertical_cube));

    // Compact, bucketed slider showing wheel/keyboard/ticks/readout styling.
    slider::SliderProps preset;
    preset.value = ui.state().get_float("quality", 2.0f);
    preset.min = 0.0f;
    preset.max = 4.0f;
    preset.step = 1.0f;
    preset.width = 140.0f;
    preset.height = 24.0f;
    preset.compact = true;
    preset.state_key = "quality";
    preset.show_ticks = true;
    preset.show_tick_labels = true;
    preset.show_value = true;
    preset.value_format = "Q%.0f";
    preset.on_change = [&ui](float next) { ui.state().set_float("quality", next); };
    preset.style.track_background = "surface_alt";
    preset.style.thumb_background = "primary";
    vertical_slider_row.child(slider::build(preset, ui));

    card.child(vertical_slider_row);
    return card;
}

} // namespace text_example
