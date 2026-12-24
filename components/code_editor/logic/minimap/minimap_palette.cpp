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

#include "minimap_palette.hpp"

namespace bamboo::code_editor::logic::minimap {

namespace {

Color pick_override(Color override_color, Color token, Color fallback) {
    if (override_color.visible()) return override_color;
    return token.visible() ? token : fallback;
}

Color role_override(SyntaxRole role, const MinimapOptions& options) {
    switch (role) {
        case SyntaxRole::Comment: return options.comment_color;
        case SyntaxRole::String: return options.string_color;
        case SyntaxRole::Keyword: return options.keyword_color;
        case SyntaxRole::Type: return options.type_color;
        case SyntaxRole::Class: return options.type_color;
        case SyntaxRole::Tag: return options.type_color;
        case SyntaxRole::Number: return options.number_color;
        case SyntaxRole::Constant: return options.number_color;
        case SyntaxRole::Error: return options.number_color;
        case SyntaxRole::Punctuation: return options.punctuation_color;
        case SyntaxRole::Function:
        case SyntaxRole::Variable:
        case SyntaxRole::Property:
        case SyntaxRole::Parameter:
        case SyntaxRole::Operator:
        case SyntaxRole::Markup:
        case SyntaxRole::Attribute:
        case SyntaxRole::Default:
        default: return options.text_color;
    }
}

} // namespace

MinimapPalette resolve_minimap_palette(const Theme& theme, const MinimapOptions& options) {
    MinimapPalette palette;
    const Color editor_surface = theme.editor_bg.visible() ? theme.editor_bg : theme.surface;
    palette.background =
        pick_override(options.background, theme.minimap_background, editor_surface);

    const Color viewport_fallback =
        theme.scrollbar_thumb.visible() ? theme.scrollbar_thumb : theme.fg_muted;
    palette.viewport = pick_override(options.viewport_fill, theme.minimap_viewport,
                                     viewport_fallback);
    const Color hover_fallback =
        theme.scrollbar_thumb_hover.visible() ? theme.scrollbar_thumb_hover
                                              : palette.viewport;
    palette.viewport_hover = pick_override(options.viewport_hover_fill,
                                           theme.minimap_viewport_hover, hover_fallback);
    palette.viewport_active = pick_override(options.viewport_active_fill,
                                            theme.minimap_viewport_active,
                                            palette.viewport_hover);
    palette.viewport_border = options.viewport_border.visible()
                                  ? options.viewport_border
                                  : theme.minimap_viewport_border;

    for (int i = 0; i < kSyntaxRoleCount; ++i) {
        const auto role = static_cast<SyntaxRole>(i);
        const Color token = syntax_role_theme_color(role, theme);
        palette.roles[i] = pick_override(role_override(role, options), token, theme.fg);
    }
    return palette;
}

} // namespace bamboo::code_editor::logic::minimap
