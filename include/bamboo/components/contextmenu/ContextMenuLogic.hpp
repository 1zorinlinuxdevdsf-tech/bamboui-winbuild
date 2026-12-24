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
#include <bamboo/components/contextmenu/ContextMenuTypes.hpp>

#include <string>
#include <string_view>

namespace bamboo::menu::logic {

enum class IconSlot { None, Start, End, Top, Bottom };

IconSlot icon_slot(std::string_view position);

// Fills in derived values: the effective panel width, theme radii and the
// clamped row metrics.
ContextMenuProps resolve(ContextMenuProps props);

// Applies the menu defaults to one row.
ResolvedItem resolve_item(const ContextMenuProps& menu, const MenuItem& item);

struct Placement {
    float left = 0.0f;
    float top = 0.0f;
};

// Icon box inside a row, in row-local logical px.
Placement icon_placement(const ContextMenuProps& menu, const ResolvedItem& item,
                         float item_width);

// Padding the label needs on each side so a start/end icon never overlaps it.
// Only the icon's own edge grows; the opposite edge keeps the item padding, so
// the label stays flush with the row instead of drifting to the middle.
struct LabelInsets {
    float left = 0.0f;
    float right = 0.0f;
};

LabelInsets label_insets(const ContextMenuProps& menu, const ResolvedItem& item);

// What selection menus report for a row: `value`, or the label when empty.
std::string option_value(const MenuItem& item);

} // namespace bamboo::menu::logic
