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

#include <bamboo/components/checkbox/CheckboxLogic.hpp>

#include <algorithm>
#include <cmath>

namespace bamboo::checkbox::logic {

namespace {

// A tick with round caps: works at 10 px and at 40 px, and nanosvg turns the
// stroke into the alpha mask the icon atlas tints.
constexpr std::string_view kDefaultCheck =
    "<svg xmlns=\"http://www.w3.org/2000/svg\" viewBox=\"0 0 24 24\" fill=\"none\" "
    "stroke=\"currentColor\" stroke-width=\"3\" stroke-linecap=\"round\" "
    "stroke-linejoin=\"round\"><path d=\"M4 12.5 9.5 18 20 6.5\"/></svg>";

} // namespace

CheckboxProps resolve(CheckboxProps props) {
    if (props.size <= 0.0f) props.size = 18.0f;
    if (props.radius >= 0.0f) {
        props.radius = std::clamp(props.radius, 0.0f, props.size * 0.5f);
    }
    if (props.border_width < 0.0f) props.border_width = 0.0f;

    if (props.check_size <= 0.0f) {
        const float scale = props.check_scale > 0.0f ? props.check_scale : 0.68f;
        props.check_size = std::round(props.size * scale);
    }
    props.check_size = std::clamp(props.check_size, 1.0f, props.size);
    return props;
}

std::string_view default_check_svg() { return kDefaultCheck; }

} // namespace bamboo::checkbox::logic
