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

#include <bamboo/component/entry.hpp>
#include <bamboo/components/resize/ResizeApi.hpp>

#include <cctype>
#include <string>

namespace {

using namespace bamboo;

resize::ResizeProps to_resize_props(const Props& props) {
    resize::ResizeProps out;

    std::string axis = props.string("axis", "horizontal");
    for (char& c : axis) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    out.axis = (axis == "vertical" || axis == "column") ? resize::ResizeAxis::Vertical
                                                        : resize::ResizeAxis::Horizontal;

    std::string handle = props.string("handle", "line");
    for (char& c : handle) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    out.handle = resize::ResizeHandle::Line;
    if (handle == "dots" || handle == "three_dots" || handle == "three-dots") {
        out.handle = resize::ResizeHandle::Dots;
    } else if (handle == "capsule" || handle == "short_line" ||
               handle == "short-line") {
        out.handle = resize::ResizeHandle::Capsule;
    } else if (handle == "hairline" || handle == "thin" || handle == "edge" ||
               handle == "seamless" || handle == "line_only" ||
               handle == "line-only" || handle == "none") {
        out.handle = resize::ResizeHandle::Hairline;
    }

    out.thickness = static_cast<float>(props.number("thickness", out.thickness));
    out.line_thickness =
        static_cast<float>(props.number("line_thickness", out.line_thickness));
    out.angle = static_cast<float>(props.number("angle", out.angle));
    out.line_color = props.string("line_color", out.line_color);
    if (out.line_color.empty()) {
        out.line_color = props.string("color", out.line_color);
    }
    out.ratio = static_cast<float>(props.number("ratio", out.ratio));
    out.min_a = static_cast<float>(props.number("min_a", out.min_a));
    out.min_b = static_cast<float>(props.number("min_b", out.min_b));
    out.radius = static_cast<float>(props.number("radius", out.radius));
    out.disabled = props.boolean("disabled", out.disabled);
    out.animated = props.boolean("animated", out.animated);
    out.key = props.string("key", out.key);
    return out;
}

Element build_resize(Ui& ui, const Props& props) {
    return resize::build(to_resize_props(props), ui);
}

} // namespace

BAMBOO_COMPONENT_ENTRY(resize, build_resize)
