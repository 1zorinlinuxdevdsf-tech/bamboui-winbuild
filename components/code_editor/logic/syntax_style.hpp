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

#include <bamboo/ui/style.hpp>
#include <bamboo/ui/theme.hpp>

#include <string_view>

namespace bamboo::code_editor::logic {

// Syntax capture category shared by the editor's highlight decoration and the
// minimap cache. Keeping the capture-name mapping in one place means both
// views color tokens identically and theme switching updates both.
//
// The categories mirror BorealChat/Innerta's 15 token slots (keyword, string,
// number, comment, function, variable, type, operator, punctuation, property,
// class, constant, parameter, tag, attribute) plus the fallback/error/markup
// buckets the engine paints directly.
enum class SyntaxRole : uint8_t {
    Default,
    Comment,
    String,
    Keyword,
    Type,
    Number,
    Operator,
    Punctuation,
    Error,
    Markup,
    Function,
    Variable,
    Property,
    Class,
    Constant,
    Parameter,
    Tag,
    Attribute,
};

inline constexpr int kSyntaxRoleCount = 18;

struct SyntaxTokenStyle {
    Color color = colors::transparent;
    FontWeight weight = FontWeight::Regular;
    bool italic = false;
    SyntaxRole role = SyntaxRole::Default;
};

namespace capture_detail {

inline bool starts_with(std::string_view value, std::string_view prefix) {
    return value.size() >= prefix.size() && value.substr(0, prefix.size()) == prefix;
}

} // namespace capture_detail

inline SyntaxRole syntax_role_for(std::string_view name) {
    using capture_detail::starts_with;
    if (starts_with(name, "comment")) return SyntaxRole::Comment;
    if (starts_with(name, "string") || starts_with(name, "character") ||
        starts_with(name, "regexp")) {
        return SyntaxRole::String;
    }
    if (starts_with(name, "constant.numeric") || starts_with(name, "number")) {
        return SyntaxRole::Number;
    }
    if (starts_with(name, "constant") || starts_with(name, "boolean") ||
        starts_with(name, "enummember") || starts_with(name, "symbol")) {
        return SyntaxRole::Constant;
    }
    if (starts_with(name, "variable.parameter") || starts_with(name, "parameter")) {
        return SyntaxRole::Parameter;
    }
    if (starts_with(name, "variable.other.property") ||
        starts_with(name, "variable.other.object.property") ||
        starts_with(name, "support.type.property-name") ||
        starts_with(name, "meta.object-literal.key") ||
        starts_with(name, "variable.member") || starts_with(name, "property")) {
        return SyntaxRole::Property;
    }
    if (starts_with(name, "variable")) return SyntaxRole::Variable;
    if (starts_with(name, "keyword.operator") || starts_with(name, "operator")) {
        return SyntaxRole::Operator;
    }
    if (starts_with(name, "keyword") || starts_with(name, "storage") ||
        starts_with(name, "modifier")) {
        return SyntaxRole::Keyword;
    }
    if (starts_with(name, "entity.name.function") ||
        starts_with(name, "support.function") || starts_with(name, "meta.function") ||
        starts_with(name, "function") || starts_with(name, "method")) {
        return SyntaxRole::Function;
    }
    if (starts_with(name, "entity.name.class") || starts_with(name, "meta.class") ||
        starts_with(name, "type.name") || starts_with(name, "class") ||
        starts_with(name, "constructor") || starts_with(name, "struct") ||
        starts_with(name, "interface")) {
        return SyntaxRole::Class;
    }
    if (starts_with(name, "entity.name.type") || starts_with(name, "support.type") ||
        starts_with(name, "type") || starts_with(name, "predefined")) {
        return SyntaxRole::Type;
    }
    if (starts_with(name, "entity.name.tag") || starts_with(name, "tag")) {
        return SyntaxRole::Tag;
    }
    if (starts_with(name, "entity.other.attribute-name") ||
        starts_with(name, "attribute") || starts_with(name, "decorator")) {
        return SyntaxRole::Attribute;
    }
    if (starts_with(name, "error")) return SyntaxRole::Error;
    if (starts_with(name, "punctuation") || starts_with(name, "delimiter")) {
        return SyntaxRole::Punctuation;
    }
    if (starts_with(name, "markup")) return SyntaxRole::Markup;
    return SyntaxRole::Default;
}

// Theme token for a syntax role. Theme::syntax_* fields are mapped from the
// active SEF theme's tokenColors slots; an unset/transparent field falls back
// to the legacy UI-role palette so a bare Theme still renders sensibly.
inline Color syntax_role_theme_color(SyntaxRole role, const Theme& theme) {
    auto pick = [](Color token, Color fallback) {
        return token.visible() ? token : fallback;
    };
    const Color primary = theme.primary.visible() ? theme.primary : theme.fg;
    const Color success = theme.success.visible() ? theme.success : theme.fg;
    const Color danger = theme.danger.visible() ? theme.danger : theme.fg;
    switch (role) {
        case SyntaxRole::Comment:
            return pick(theme.syntax_comment, theme.fg_muted);
        case SyntaxRole::String:
            return pick(theme.syntax_string, success);
        case SyntaxRole::Keyword:
            return pick(theme.syntax_keyword, primary);
        case SyntaxRole::Function:
            return pick(theme.syntax_function, primary);
        case SyntaxRole::Variable:
            return pick(theme.syntax_variable, theme.fg);
        case SyntaxRole::Type:
            return pick(theme.syntax_type, primary);
        case SyntaxRole::Number:
            return pick(theme.syntax_number, danger);
        case SyntaxRole::Constant:
            return pick(theme.syntax_constant, danger);
        case SyntaxRole::Operator:
            return pick(theme.syntax_operator, theme.fg);
        case SyntaxRole::Punctuation:
            return pick(theme.syntax_punctuation, theme.fg_muted);
        case SyntaxRole::Property:
            return pick(theme.syntax_property, theme.fg);
        case SyntaxRole::Class:
            return pick(theme.syntax_class, primary);
        case SyntaxRole::Parameter:
            return pick(theme.syntax_parameter, theme.fg);
        case SyntaxRole::Tag:
            return pick(theme.syntax_tag, primary);
        case SyntaxRole::Attribute:
            return pick(theme.syntax_attribute, primary);
        case SyntaxRole::Error:
            return danger;
        case SyntaxRole::Markup:
            return pick(theme.syntax_keyword, primary);
        case SyntaxRole::Default:
        default:
            return theme.fg;
    }
}

inline SyntaxTokenStyle syntax_style_for(std::string_view name, const Theme& theme) {
    SyntaxTokenStyle style;
    style.role = syntax_role_for(name);
    style.color = syntax_role_theme_color(style.role, theme);
    if (style.role == SyntaxRole::Comment) {
        style.italic = true;
    } else if (style.role == SyntaxRole::Markup &&
               capture_detail::starts_with(name, "markup.heading")) {
        style.weight = FontWeight::SemiBold;
    } else if (style.role == SyntaxRole::Markup &&
               capture_detail::starts_with(name, "markup.bold")) {
        style.weight = FontWeight::Bold;
    } else if (style.role == SyntaxRole::Markup &&
               capture_detail::starts_with(name, "markup.italic")) {
        style.italic = true;
    }
    return style;
}

} // namespace bamboo::code_editor::logic
