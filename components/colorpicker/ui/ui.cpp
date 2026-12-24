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
#include <bamboo/components/colorpicker/ColorPickerApi.hpp>

namespace {

using namespace bamboo;

colorpicker::ColorPickerProps to_colorpicker_props(const Props& props) {
    colorpicker::ColorPickerProps out;
    out.value = props.string("value", out.value);
    out.width = static_cast<int>(props.number("width", static_cast<double>(out.width)));
    out.show_alpha = props.boolean("show_alpha", out.show_alpha);
    out.show_presets = props.boolean("show_presets", out.show_presets);
    out.compact = props.boolean("compact", out.compact);
    out.alpha = props.number("alpha", out.alpha);
    out.state_key = props.string("state_key", out.state_key);
    return out;
}

Element build_colorpicker(Ui& ui, const Props& props) {
    return colorpicker::build(ui, to_colorpicker_props(props));
}

} // namespace

BAMBOO_COMPONENT_ENTRY(colorpicker, build_colorpicker)
