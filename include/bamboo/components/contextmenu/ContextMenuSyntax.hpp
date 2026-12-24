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
#include <bamboo/components/button/ButtonTypes.hpp>
#include <bamboo/components/contextmenu/ContextMenuTypes.hpp>
#include <bamboo/ui/color.hpp>
#include <bamboo/ui/element.hpp>

#include <string_view>

namespace bamboo::menu::syntax {

// Parses "#rrggbb", "#rgb", theme tokens ("surface", "primary", ...) or an
// empty string, which resolves to `fallback`.
Color color(std::string_view value, Color fallback);

// Panel chrome: box, padding, gap, background, outline and radius.
void apply(Element& el, const ContextMenuProps& props);

// The internal button of one row. Rows are real buttons, so they keep the
// component's outline, radius and hover paint.
button::ButtonProps item_button(const ContextMenuProps& menu, const ResolvedItem& item,
                                float width);

} // namespace bamboo::menu::syntax
