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
#include <array>
#include <bamboo/ui/color.hpp>
#include <bamboo/ui/style.hpp>

namespace bamboo {

// Design tokens. Components never hardcode colors: they read from the theme.
// Values are OKLCH-derived so light/dark stay perceptually balanced.
struct Theme {
    Color bg{};
    Color surface{};
    Color surface_alt{};
    Color fg{};
    Color fg_muted{};
    Color border{};
    Color primary{};
    Color primary_fg{};
    Color danger{};
    Color success{};

    // Editor surface + indentation guides. Scrakk maps these from the SEF
    // theme's resolved editor background (activityBarBg -> surface) and
    // --indent-guide-color, so the editor follows the same variables as
    // BorealChat's Innerta theme bridge.
    Color editor_bg{};
    Color indent_guide{};

    // Editor syntax token colors, mirroring the 15 TextMate/SEF theme slots
    // (BorealChat tokenColors -> Innerta SetInnertaTokenColor). Empty falls
    // back to the legacy UI-role mapping in the editor's syntax_style.
    Color syntax_keyword{};
    Color syntax_string{};
    Color syntax_comment{};
    Color syntax_function{};
    Color syntax_variable{};
    Color syntax_type{};
    Color syntax_number{};
    Color syntax_operator{};
    Color syntax_punctuation{};
    Color syntax_property{};
    Color syntax_class{};
    Color syntax_constant{};
    Color syntax_parameter{};
    Color syntax_tag{};
    Color syntax_attribute{};

    // Terminal ANSI palette in xterm order (black..white, brightBlack..brightWhite).
    // Defaults reproduce the engine palette; SEF themes override via `ansi`.
    std::array<Color, 16> terminal_ansi{};

    // Scrollbar tokens. Components can override every part through
    // ScrollOptions / ScrollbarStyle, but an unstyled scrollbar uses these so
    // the renderer never hardcodes a scrollbar color or alpha.
    Color scrollbar_thumb{};
    Color scrollbar_thumb_hover{};
    Color scrollbar_track{};

    // Minimap tokens (Zed-style: translucent editor surface + neutral
    // viewport thumb with idle/hover/drag states). Components can override
    // every part through MinimapOptions; transparent tokens fall back to the
    // surface/scrollbar tokens in the minimap palette resolver.
    Color minimap_background{};
    Color minimap_viewport{};
    Color minimap_viewport_hover{};
    Color minimap_viewport_active{};
    Color minimap_viewport_border{};

    // Inline IME composition (preedit) and candidate surfaces. Components and
    // the renderer read these; no preedit/candidate color is hardcoded.
    Color ime_preedit{};
    Color ime_preedit_underline{};
    Color ime_preedit_background{};
    Color ime_preedit_selection{};
    Color ime_candidate_background{};
    Color ime_candidate_text{};
    Color ime_candidate_selected{};

    // Theme defaults when a theme does not declare its own radius tokens.
    // Scrakk theme manifests can still override every one of these.
    float radius_xs = 5.0f;
    float radius_sm = 8.0f;
    float radius_md = 12.0f;
    float radius_lg = 16.0f;
    float radius_xl = 22.0f;
    // Panel chrome radius (layout slots). Defaults to the md step, matching
    // what panels were hardcoded to before themes carried their own radius.
    float radius_panel = 12.0f;
    // Input-field radius (text fields, selects): themes carry it as
    // radius.input, distinct from the md step used by panels and buttons.
    float radius_input = 12.0f;

    float font_size = 15.0f;
    float line_height = 1.35f;
    float space = 4.0f;

    // Shadows. One color per theme; the presets only pick a blur and an offset,
    // so a component never carries a shadow color of its own.
    Color shadow_color{};
    float shadow_blur_sm = 6.0f;
    float shadow_blur_md = 14.0f;
    float shadow_blur_lg = 24.0f;
    float shadow_dy_sm = 2.0f;
    float shadow_dy_md = 6.0f;
    float shadow_dy_lg = 10.0f;

    static Theme dark();
    static Theme light();

    static Theme& current();
    static void set(const Theme& theme);
};

// Tailwind-ish spacing scale: space_4() == 16 logical px.
inline float space(int step) { return float(step) * 4.0f; }

} // namespace bamboo
