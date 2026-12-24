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

#include "../syntax_style.hpp"

#include <bamboo/components/code_editor/CodeEditorTypes.hpp>
#include <bamboo/ui/color.hpp>
#include <bamboo/ui/theme.hpp>

namespace bamboo::code_editor::logic::minimap {

inline bool minimap_color_equal(Color a, Color b) {
    return a.r == b.r && a.g == b.g && a.b == b.b && a.a == b.a;
}

// Every color the minimap paints, resolved once per build from
// MinimapOptions overrides + Theme tokens. No color literals live in the UI
// code: options -> theme token -> existing theme fallback.
struct MinimapPalette {
    Color background{};
    Color viewport{};
    Color viewport_hover{};
    Color viewport_active{};
    Color viewport_border{};
    Color roles[kSyntaxRoleCount]{};

    [[nodiscard]] Color role_color(SyntaxRole role) const {
        const int index = int(role);
        if (index < 0 || index >= kSyntaxRoleCount) return roles[int(SyntaxRole::Default)];
        return roles[index];
    }
};

MinimapPalette resolve_minimap_palette(const Theme& theme, const MinimapOptions& options);

} // namespace bamboo::code_editor::logic::minimap
