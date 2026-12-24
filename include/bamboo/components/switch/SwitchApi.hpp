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
#include <bamboo/components/switch/SwitchTypes.hpp>
#include <bamboo/ui/element.hpp>

#include <string>
#include <string_view>

namespace bamboo {
class Ui;
}

namespace bamboo::toggle {

// Builds the switch: a track plus an absolutely positioned thumb.
Element build(const SwitchProps& props);

// The same switch, with an arbitrary element inside the thumb: a shape, a
// glyph, a tiny image. The caller owns that element's size.
Element build(const SwitchProps& props, Element content);

// Host-aware forms: the thumb travels along the clip the component binds to
// its "state" role in data/component.json. Without a Ui the switch snaps.
Element build(const SwitchProps& props, Ui& ui);
Element build(const SwitchProps& props, Element content, Ui& ui);

// Resolves `thumb` the same way the icon component does: a raw "<svg ...>"
// string wins, then an icon-pack name, then an empty string (plain thumb).
std::string thumb_svg(std::string_view thumb);

// Generic Props form used by ComponentRegistry.
Props to_props(const SwitchProps& props);

} // namespace bamboo::toggle
