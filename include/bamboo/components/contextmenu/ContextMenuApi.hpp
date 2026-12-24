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

#pragma once
#include <bamboo/component/props.hpp>
#include <bamboo/components/contextmenu/ContextMenuTypes.hpp>
#include <bamboo/ui/element.hpp>

#include <string>
#include <string_view>

namespace bamboo::menu {

// Builds the panel. Position it yourself with Element::absolute()/index(), or
// let select::build() place it under a trigger.
Element build(const ContextMenuProps& props);

// Resolves `icon` like the icon component: a raw "<svg ...>" string wins, then
// an icon-pack name, then an empty string.
std::string icon_svg(std::string_view icon);

// Generic Props form used by ComponentRegistry. Items are typed C++ data, so a
// registry-built panel carries the chrome and no rows.
Props to_props(const ContextMenuProps& props);

} // namespace bamboo::menu
