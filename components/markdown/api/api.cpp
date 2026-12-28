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

// Public surface: view(), outline(), the registry builder and the manifest
// property mapping. The typed ViewProps form is the one apps should reach for;
// the registry form exposes the scalar subset declared in component.json.

#include "../ui/MarkdownUi.hpp"

#include <bamboo/component/entry.hpp>
#include <bamboo/components/markdown/MarkdownApi.hpp>

#include <cstdio>

namespace {

using namespace bamboo;

Color stream_parse_color(std::string_view text, Color fallback) {
    auto trim = [](std::string_view v) {
        size_t a = 0, b = v.size();
        while (a < b && (v[a] == ' ' || v[a] == '\t' || v[a] == '\n' || v[a] == '\r')) ++a;
        while (b > a && (v[b - 1] == ' ' || v[b - 1] == '\t' || v[b - 1] == '\n' || v[b - 1] == '\r')) --b;
        return v.substr(a, b - a);
    };
    text = trim(text);
    if (text.empty()) return fallback;
    if (text == "none" || text == "transparent") return colors::transparent;
    const Theme& theme = Theme::current();
    if (text == "bg") return theme.bg;
    if (text == "surface") return theme.surface;
    if (text == "surface_alt" || text == "surfaceRaised") return theme.surface_alt;
    if (text == "fg" || text == "text") return theme.fg;
    if (text == "fg_muted" || text == "textMuted") return theme.fg_muted;
    if (text == "border") return theme.border;
    if (text == "primary" || text == "accent") return theme.primary;
    if (text == "primary_fg") return theme.primary_fg;
    if (text == "danger" || text == "error") return theme.danger;
    if (text == "success") return theme.success;
    if (!text.empty() && text.front() == '#') text.remove_prefix(1);
    auto hex = [](char c) -> int {
        if (c >= '0' && c <= '9') return c - '0';
        if (c >= 'a' && c <= 'f') return c - 'a' + 10;
        if (c >= 'A' && c <= 'F') return c - 'A' + 10;
        return -1;
    };
    if (text.size() == 3 || text.size() == 4) {
        int r = hex(text[0]), g = hex(text[1]), b = hex(text[2]);
        int a = text.size() == 4 ? hex(text[3]) : 15;
        if (r < 0 || g < 0 || b < 0 || a < 0) return fallback;
        return Color{uint8_t(r * 17), uint8_t(g * 17), uint8_t(b * 17), uint8_t(a * 17)};
    }
    if (text.size() == 6 || text.size() == 8) {
        int r = hex(text[0]) * 16 + hex(text[1]);
        int g = hex(text[2]) * 16 + hex(text[3]);
        int b = hex(text[4]) * 16 + hex(text[5]);
        int a = text.size() == 8 ? hex(text[6]) * 16 + hex(text[7]) : 255;
        if (r < 0 || g < 0 || b < 0 || a < 0) return fallback;
        return Color{uint8_t(r), uint8_t(g), uint8_t(b), uint8_t(a)};
    }
    return fallback;
}

std::string stream_color_hex(Color c) {
    if (!c.visible()) return {};
    char buf[16];
    if (c.a == 255) std::snprintf(buf, sizeof(buf), "#%02x%02x%02x", c.r, c.g, c.b);
    else std::snprintf(buf, sizeof(buf), "#%02x%02x%02x%02x", c.r, c.g, c.b, c.a);
    return buf;
}

markdown::StreamingCaretMode stream_caret_mode(std::string_view value) {
    if (value == "none" || value == "off" || value == "false" || value == "disabled") {
        return markdown::StreamingCaretMode::None;
    }
    if (value == "svg" || value == "custom" || value == "image") {
        return markdown::StreamingCaretMode::Svg;
    }
    return markdown::StreamingCaretMode::Block;
}

const char* stream_caret_name(markdown::StreamingCaretMode mode) {
    switch (mode) {
        case markdown::StreamingCaretMode::None: return "none";
        case markdown::StreamingCaretMode::Svg: return "svg";
        case markdown::StreamingCaretMode::Block:
        default: return "block";
    }
}

} // namespace

namespace bamboo::markdown {

Element view(Ui& ui, std::string_view source) {
    ViewProps props;
    props.source = std::string(source);
    return ui::document(ui, props);
}

Element view(Ui& ui, const ViewProps& props) { return ui::document(ui, props); }

Props to_props(const ViewProps& props) {
    Props out;
    out.set("source", props.source);
    out.set("key", props.key);
    out.set("selectable", props.selectable);
    out.set("streaming", props.streaming);
    out.set("streaming_caret", std::string(stream_caret_name(props.streaming_caret)));
    out.set("streaming_svg", props.streaming_svg);
    out.set("streaming_svg_width", double(props.streaming_svg_width));
    out.set("streaming_svg_height", double(props.streaming_svg_height));
    out.set("streaming_color", stream_color_hex(props.streaming_color));
    out.set("scroll", props.scroll);
    out.set("copy_button", props.copy_button);
    out.set("line_numbers", props.line_numbers);
    out.set("highlight", props.highlight);
    out.set("show_properties", props.show_properties);
    out.set("footnotes_section", props.footnotes_section);
    out.set("callout_icons", props.callout_icons);
    out.set("code_max_height", double(props.code_max_height));
    out.set("code_wrap", props.code_wrap);
    out.set("math_typeset", props.math_typeset);
    out.set("heading_permalinks", props.heading_permalinks);
    out.set("show_footnote_backrefs", props.show_footnote_backrefs);
    out.set("show_outline_active", props.show_outline_active);
    out.set("properties_editable", props.properties_editable);
    out.set("style_version", double(props.style_version));
    out.set("editing", props.editing);
    out.set("live_preview", props.live_preview);
    out.set("search_query", props.search_query);
    out.set("search_case_sensitive", props.search_case_sensitive);
    out.set("search_highlight", props.search_highlight);
    out.set("edit_hint", props.edit_hint);
    out.set("edit_hint_active", props.edit_hint_active);
    out.set("gfm", props.options.gfm);
    out.set("obsidian", props.options.obsidian);
    out.set("math", props.options.math);
    out.set("frontmatter", props.options.frontmatter);
    out.set("emoji", props.options.emoji);
    out.set("html", props.options.html);
    out.set("containers", props.options.containers);
    out.set("definitions", props.options.definitions);
    out.set("block_ids", props.options.block_ids);
    out.set("heading_attributes", props.options.heading_attributes);
    out.set("inline_footnotes", props.options.inline_footnotes);
    out.set("super_script", props.options.super_script);
    out.set("smart_punctuation", props.options.smart_punctuation);
    out.set("email_autolinks", props.options.email_autolinks);
    out.set("toc", props.options.toc);
    out.set("max_depth", double(props.options.max_depth));
    out.set("max_columns", double(props.options.max_columns));
    out.set("size", double(props.typography.size));
    out.set("line_height", double(props.typography.line_height));
    out.set("max_width", double(props.typography.max_width));
    out.set("code_scale", double(props.typography.code_scale));
    out.set("code_family", props.typography.code_family);
    out.set("image_allow_remote", props.image_limits.allow_remote);
    out.set("image_allow_data", props.image_limits.allow_data);
    out.set("image_allow_svg", props.image_limits.allow_svg);
    out.set("virtualize", props.virtualize);
    out.set("virtual_width", double(props.virtual_width));
    out.set("virtual_height", double(props.virtual_height));
    out.set("virtual_overscan", double(props.virtual_overscan));
    return out;
}

} // namespace bamboo::markdown

namespace {

using namespace bamboo;

markdown::ViewProps to_view_props(const Props& props) {
    markdown::ViewProps out;
    out.source = props.string("source");
    out.key = props.string("key", "md");
    out.selectable = props.boolean("selectable", true);
    out.streaming = props.boolean("streaming", false);
    out.streaming_caret = stream_caret_mode(props.string("streaming_caret", "block"));
    out.streaming_svg = props.string("streaming_svg", "");
    out.streaming_svg_width = static_cast<float>(props.number("streaming_svg_width", 0.0));
    out.streaming_svg_height = static_cast<float>(props.number("streaming_svg_height", 0.0));
    out.streaming_color = stream_parse_color(props.string("streaming_color", ""),
                                              colors::transparent);
    out.scroll = props.boolean("scroll", false);
    out.copy_button = props.boolean("copy_button", true);
    out.line_numbers = props.boolean("line_numbers", false);
    out.highlight = props.boolean("highlight", true);
    out.show_properties = props.boolean("show_properties", true);
    out.footnotes_section = props.boolean("footnotes_section", true);
    out.callout_icons = props.boolean("callout_icons", true);
    out.code_max_height = static_cast<float>(props.number("code_max_height", 0.0));
    out.code_wrap = props.boolean("code_wrap", false);
    out.math_typeset = props.boolean("math_typeset", true);
    out.heading_permalinks = props.boolean("heading_permalinks", false);
    out.show_footnote_backrefs = props.boolean("show_footnote_backrefs", true);
    out.show_outline_active = props.boolean("show_outline_active", true);
    out.properties_editable = props.boolean("properties_editable", false);
    out.style_version = static_cast<uint64_t>(props.number("style_version", 0));
    out.editing = props.boolean("editing", false);
    out.live_preview = props.boolean("live_preview", false);
    out.search_query = props.string("search_query", "");
    out.search_case_sensitive = props.boolean("search_case_sensitive", false);
    out.search_highlight = props.boolean("search_highlight", true);
    out.edit_hint = props.string("edit_hint", "Click a block to edit it");
    out.edit_hint_active = props.string("edit_hint_active", "Editing source · Esc to return to the view");
    out.options.gfm = props.boolean("gfm", true);
    out.options.obsidian = props.boolean("obsidian", true);
    out.options.math = props.boolean("math", true);
    out.options.frontmatter = props.boolean("frontmatter", true);
    out.options.emoji = props.boolean("emoji", true);
    out.options.html = props.boolean("html", true);
    out.options.containers = props.boolean("containers", true);
    out.options.definitions = props.boolean("definitions", true);
    out.options.block_ids = props.boolean("block_ids", true);
    out.options.heading_attributes = props.boolean("heading_attributes", true);
    out.options.inline_footnotes = props.boolean("inline_footnotes", true);
    out.options.super_script = props.boolean("super_script", true);
    out.options.smart_punctuation = props.boolean("smart_punctuation", false);
    out.options.email_autolinks = props.boolean("email_autolinks", true);
    out.options.toc = props.boolean("toc", false);
    out.options.max_depth = int(props.number("max_depth", 32));
    out.options.max_columns = int(props.number("max_columns", 64));
    out.typography.size = static_cast<float>(props.number("size", 0.0));
    out.typography.line_height = static_cast<float>(props.number("line_height", 1.6));
    out.typography.max_width = static_cast<float>(props.number("max_width", 0.0));
    out.typography.code_scale = static_cast<float>(props.number("code_scale", 0.9));
    out.typography.code_family = props.string("code_family", "monospace");
    out.image_limits.allow_remote = props.boolean("image_allow_remote", false);
    out.image_limits.allow_data = props.boolean("image_allow_data", true);
    out.image_limits.allow_svg = props.boolean("image_allow_svg", true);
    out.virtualize = props.boolean("virtualize", false);
    out.virtual_width = static_cast<float>(props.number("virtual_width", 0.0));
    out.virtual_height = static_cast<float>(props.number("virtual_height", 0.0));
    out.virtual_overscan = static_cast<float>(props.number("virtual_overscan", 400.0));
    return out;
}

Element build_markdown(Ui& ui, const Props& props) {
    return markdown::ui::document(ui, to_view_props(props));
}

} // namespace

BAMBOO_COMPONENT_ENTRY(markdown, build_markdown)
