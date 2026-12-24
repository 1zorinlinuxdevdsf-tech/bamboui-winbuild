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

#include <bamboo/components/select/SelectLogic.hpp>

#include <bamboo/ui/theme.hpp>

#include <algorithm>

namespace bamboo::select::logic {

SelectProps resolve(SelectProps props) {
    const Theme& theme = Theme::current();

    if (props.name.empty()) props.name = "select";
    props.width = std::max(1.0f, props.width);
    props.height = std::max(1.0f, props.height);
    props.radius = props.radius < 0.0f ? theme.radius_input : std::max(0.0f, props.radius);
    props.border_width = std::max(0.0f, props.border_width);
    props.text_size = std::clamp(props.text_size, 1.0f, 512.0f);
    props.padding_x = std::max(0.0f, props.padding_x);
    props.chevron_size = props.chevron_size <= 0.0f ? 14.0f : props.chevron_size;
    props.chevron_size = std::min(props.chevron_size, props.height);
    props.chevron_padding = std::max(0.0f, props.chevron_padding);
    props.menu_offset = std::max(0.0f, props.menu_offset);
    return props;
}

std::string option_value(const menu::MenuItem& item) {
    return item.value.empty() ? item.label : item.value;
}

bool is_selected(const SelectProps& props, const menu::MenuItem& item) {
    return !props.value.empty() && option_value(item) == props.value;
}

} // namespace bamboo::select::logic
