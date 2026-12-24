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

#include <bamboo/ui/theme.hpp>

namespace bamboo {

namespace {
Theme g_theme = Theme::dark();
}

Theme Theme::dark() {
    Theme t;
    // Neutral greys: chroma 0, so no hue leaks a blue/violet cast into the UI.
    t.bg = oklch(0.18f, 0.0f, 0.0f);
    t.surface = oklch(0.235f, 0.0f, 0.0f);
    t.surface_alt = oklch(0.28f, 0.0f, 0.0f);
    t.fg = oklch(0.97f, 0.0f, 0.0f);
    t.fg_muted = oklch(0.70f, 0.0f, 0.0f);
    t.border = oklch(0.32f, 0.0f, 0.0f);
    t.primary = oklch(0.68f, 0.17f, 152.0f); // bamboo green
    t.primary_fg = oklch(0.16f, 0.02f, 152.0f);
    t.danger = oklch(0.65f, 0.20f, 25.0f);
    t.success = oklch(0.72f, 0.16f, 150.0f);
    t.editor_bg = t.surface;
    t.indent_guide = Color{t.border.r, t.border.g, t.border.b, 110};
    t.syntax_keyword = t.primary;
    t.syntax_string = t.success;
    t.syntax_comment = t.fg_muted;
    t.syntax_function = t.primary;
    t.syntax_variable = t.fg;
    t.syntax_type = t.primary;
    t.syntax_number = t.danger;
    t.syntax_operator = t.fg;
    t.syntax_punctuation = t.fg_muted;
    t.syntax_property = t.fg;
    t.syntax_class = t.primary;
    t.syntax_constant = t.danger;
    t.syntax_parameter = t.fg;
    t.syntax_tag = t.primary;
    t.syntax_attribute = t.primary;
    t.terminal_ansi = {rgb(0x1B1B1F), rgb(0xE06C75), rgb(0x98C379), rgb(0xE5C07B),
                       rgb(0x61AFEF), rgb(0xC678DD), rgb(0x56B6C2), rgb(0xD7DAE0),
                       rgb(0x5C6370), rgb(0xE06C75), rgb(0x98C379), rgb(0xE5C07B),
                       rgb(0x61AFEF), rgb(0xC678DD), rgb(0x56B6C2), rgb(0xFFFFFF)};
    t.shadow_color = rgba(0x000000, 110);
    t.scrollbar_thumb = with_alpha(t.fg_muted, 0.65f);
    t.scrollbar_thumb_hover = with_alpha(t.fg_muted, 0.95f);
    t.scrollbar_track = colors::transparent;
    t.minimap_background = with_alpha(t.surface, 0.72f);
    t.minimap_viewport = with_alpha(t.fg_muted, 0.28f);
    t.minimap_viewport_hover = with_alpha(t.fg_muted, 0.40f);
    t.minimap_viewport_active = with_alpha(t.fg_muted, 0.52f);
    t.minimap_viewport_border = with_alpha(t.fg_muted, 0.45f);
    t.ime_preedit = t.primary;
    t.ime_preedit_underline = t.primary;
    t.ime_preedit_background = with_alpha(t.primary, 0.12f);
    t.ime_preedit_selection = with_alpha(t.primary, 0.28f);
    t.ime_candidate_background = with_alpha(t.surface_alt, 0.96f);
    t.ime_candidate_text = t.fg;
    t.ime_candidate_selected = with_alpha(t.primary, 0.28f);
    return t;
}

Theme Theme::light() {
    Theme t;
    t.bg = oklch(0.985f, 0.0f, 0.0f);
    t.surface = oklch(1.0f, 0.0f, 0.0f);
    t.surface_alt = oklch(0.96f, 0.0f, 0.0f);
    t.fg = oklch(0.22f, 0.0f, 0.0f);
    t.fg_muted = oklch(0.50f, 0.0f, 0.0f);
    t.border = oklch(0.88f, 0.0f, 0.0f);
    t.primary = oklch(0.55f, 0.16f, 152.0f);
    t.primary_fg = oklch(0.99f, 0.002f, 152.0f);
    t.danger = oklch(0.58f, 0.20f, 25.0f);
    t.success = oklch(0.60f, 0.15f, 150.0f);
    t.editor_bg = t.surface;
    t.indent_guide = Color{t.border.r, t.border.g, t.border.b, 110};
    t.syntax_keyword = t.primary;
    t.syntax_string = t.success;
    t.syntax_comment = t.fg_muted;
    t.syntax_function = t.primary;
    t.syntax_variable = t.fg;
    t.syntax_type = t.primary;
    t.syntax_number = t.danger;
    t.syntax_operator = t.fg;
    t.syntax_punctuation = t.fg_muted;
    t.syntax_property = t.fg;
    t.syntax_class = t.primary;
    t.syntax_constant = t.danger;
    t.syntax_parameter = t.fg;
    t.syntax_tag = t.primary;
    t.syntax_attribute = t.primary;
    t.terminal_ansi = {rgb(0x1B1B1F), rgb(0xE06C75), rgb(0x98C379), rgb(0xE5C07B),
                       rgb(0x61AFEF), rgb(0xC678DD), rgb(0x56B6C2), rgb(0xD7DAE0),
                       rgb(0x5C6370), rgb(0xE06C75), rgb(0x98C379), rgb(0xE5C07B),
                       rgb(0x61AFEF), rgb(0xC678DD), rgb(0x56B6C2), rgb(0xFFFFFF)};
    // Much lighter: premultiplied black at 110 reads dirty over white.
    t.shadow_color = rgba(0x000000, 45);
    t.scrollbar_thumb = with_alpha(t.fg_muted, 0.65f);
    t.scrollbar_thumb_hover = with_alpha(t.fg_muted, 0.95f);
    t.scrollbar_track = colors::transparent;
    t.minimap_background = with_alpha(t.surface, 0.72f);
    t.minimap_viewport = with_alpha(t.fg_muted, 0.28f);
    t.minimap_viewport_hover = with_alpha(t.fg_muted, 0.40f);
    t.minimap_viewport_active = with_alpha(t.fg_muted, 0.52f);
    t.minimap_viewport_border = with_alpha(t.fg_muted, 0.45f);
    t.ime_preedit = t.primary;
    t.ime_preedit_underline = t.primary;
    t.ime_preedit_background = with_alpha(t.primary, 0.12f);
    t.ime_preedit_selection = with_alpha(t.primary, 0.28f);
    t.ime_candidate_background = with_alpha(t.surface_alt, 0.96f);
    t.ime_candidate_text = t.fg;
    t.ime_candidate_selected = with_alpha(t.primary, 0.28f);
    return t;
}

Theme& Theme::current() { return g_theme; }

void Theme::set(const Theme& theme) { g_theme = theme; }

} // namespace bamboo
