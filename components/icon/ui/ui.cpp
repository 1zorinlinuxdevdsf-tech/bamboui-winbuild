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

#include "IconUi.hpp"

#include <bamboo/component/entry.hpp>
#include <bamboo/components/icon/IconApi.hpp>

namespace bamboo::icon::ui {

Element build(const IconProps& props) { return ::bamboo::icon::build(props); }

} // namespace bamboo::icon::ui

namespace {

using namespace bamboo;

icon::IconProps to_icon_props(const Props& props) {
    icon::IconProps out;
    out.name = props.string("name", out.name);
    out.size = static_cast<float>(props.number("size", out.size));
    out.color = props.string("color", out.color);
    return out;
}

Element build_icon(Ui&, const Props& props) {
    return icon::ui::build(to_icon_props(props));
}

} // namespace

BAMBOO_COMPONENT_ENTRY(icon, build_icon)
