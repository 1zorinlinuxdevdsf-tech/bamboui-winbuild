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

// Slider card: the same host-owned value drawn as four different shapes.

#include "cards.hpp"

#include <bamboo/components/slider/SliderApi.hpp>

#include <string>

using namespace bamboo;

namespace text_example {

Element slider_card(Ui& ui) {
    const Theme& t = ui.theme();
    // Host-owned value: the window keeps it across a reload.
    const float volume = ui.state().get_float("volume", 40.0f);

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
    volume_slider.shape = slider::SliderShape::Oval;
    volume_slider.on_change = [&ui](float next) { ui.state().set_float("volume", next); };
    slider_row.child(slider::build(volume_slider));

    slider::SliderProps volume_cube;
    volume_cube.value = volume;
    volume_cube.width = 144.0f;
    volume_cube.step = 1.0f;
    volume_cube.thumb_size = 14.0f;
    volume_cube.shape = slider::SliderShape::Cube;
    volume_cube.radius = 4.0f;
    volume_cube.on_change = [&ui](float next) { ui.state().set_float("volume", next); };
    slider_row.child(slider::build(volume_cube));
    card.child(slider_row);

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
    vertical_cube.shape = slider::SliderShape::Cube;
    vertical_cube.radius = 4.0f;
    vertical_cube.orientation = slider::SliderOrientation::Vertical;
    vertical_cube.on_change = [&ui](float next) { ui.state().set_float("volume", next); };
    vertical_slider_row.child(slider::build(vertical_cube));

    card.child(vertical_slider_row);
    return card;
}

} // namespace text_example
