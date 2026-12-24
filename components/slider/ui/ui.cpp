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

#include "SliderUi.hpp"

#include <bamboo/component/entry.hpp>
#include <bamboo/components/slider/SliderApi.hpp>

#include <cctype>
#include <string>

namespace bamboo::slider::ui {

Element build(const SliderProps& props) { return ::bamboo::slider::build(props); }

} // namespace bamboo::slider::ui

namespace {

using namespace bamboo;

slider::SliderProps to_slider_props(const Props& props) {
    slider::SliderProps out;
    out.value = static_cast<float>(props.number("value", out.value));
    out.min = static_cast<float>(props.number("min", out.min));
    out.max = static_cast<float>(props.number("max", out.max));
    out.step = static_cast<float>(props.number("step", out.step));
    out.width = static_cast<float>(props.number("width", out.width));
    out.height = static_cast<float>(props.number("height", out.height));
    out.track_height = static_cast<float>(props.number("track_height", out.track_height));
    out.thumb_size = static_cast<float>(props.number("thumb_size", out.thumb_size));
    std::string shape = props.string("shape", "oval");
    for (char& c : shape) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    out.shape = (shape == "cube" || shape == "square") ? slider::SliderShape::Cube
                                                         : slider::SliderShape::Oval;
    std::string orientation = props.string("orientation", "horizontal");
    for (char& c : orientation) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    out.orientation = orientation == "vertical" ? slider::SliderOrientation::Vertical
                                                 : slider::SliderOrientation::Horizontal;
    out.radius = static_cast<float>(props.number("radius", out.radius));
    out.disabled = props.boolean("disabled", out.disabled);
    return out;
}

Element build_slider(Ui& ui, const Props& props) {
    return slider::build(to_slider_props(props), ui);
}

} // namespace

BAMBOO_COMPONENT_ENTRY(slider, build_slider)
