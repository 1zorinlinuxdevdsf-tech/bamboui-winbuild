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
