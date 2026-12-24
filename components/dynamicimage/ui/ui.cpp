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

#include "DynamicImageUi.hpp"

#include <bamboo/component/entry.hpp>
#include <bamboo/components/dynamicimage/DynamicImageApi.hpp>

namespace bamboo::dynamicimage::ui {

Element build(const DynamicImageProps& props) { return ::bamboo::dynamicimage::build(props); }

} // namespace bamboo::dynamicimage::ui

namespace {

using namespace bamboo;

dynamicimage::DynamicImageProps to_dynamic_image_props(const Props& props) {
    dynamicimage::DynamicImageProps out;
    out.width = static_cast<float>(props.number("width", out.width));
    out.height = static_cast<float>(props.number("height", out.height));
    const std::string fit = props.string("fit", "contain");
    if (fit == "stretch") out.fit = dynamicimage::Fit::Stretch;
    else if (fit == "cover") out.fit = dynamicimage::Fit::Cover;
    else out.fit = dynamicimage::Fit::Contain;
    out.radius = static_cast<float>(props.number("radius", out.radius));
    out.radius_tl = static_cast<float>(props.number("radius_tl", out.radius_tl));
    out.radius_tr = static_cast<float>(props.number("radius_tr", out.radius_tr));
    out.radius_br = static_cast<float>(props.number("radius_br", out.radius_br));
    out.radius_bl = static_cast<float>(props.number("radius_bl", out.radius_bl));
    out.border = props.boolean("border", out.border);
    out.border_width = static_cast<float>(props.number("border_width", out.border_width));
    out.border_color = props.string("border_color", out.border_color);
    out.background = props.string("background", out.background);
    out.opacity = static_cast<float>(props.number("opacity", out.opacity));
    // The texture is typed C++ data and cannot travel in Props: a
    // registry-built dynamicimage paints the surface chrome (size, radius,
    // background) with no frame, exactly like a registry-built select opens
    // no options. Use dynamicimage::build(DynamicImageProps) for live frames.
    return out;
}

Element build_dynamicimage(Ui&, const Props& props) {
    return dynamicimage::ui::build(to_dynamic_image_props(props));
}

} // namespace

BAMBOO_COMPONENT_ENTRY(dynamicimage, build_dynamicimage)
