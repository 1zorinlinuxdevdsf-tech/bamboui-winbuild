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

// Public surface: view(), outline(), parse() and the registry builder. The
// registry form is what ui.components().create("markdown", …) uses; the typed
// form takes ViewProps directly and is the one apps should reach for.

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
    if (value == "none" || value == "off" || value == "false" || value == "disabled")
        return markdown::StreamingCaretMode::None;
    if (value == "svg" || value == "custom" || value == "image")
        return markdown::StreamingCaretMode::Svg;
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

Element outline(Ui& ui, const Document& doc, std::string_view key, int max_level) {
    return ui::outline(ui, doc, key, max_level);
}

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
    out.set("gfm", props.options.gfm);
    out.set("obsidian", props.options.obsidian);
    out.set("math", props.options.math);
    out.set("frontmatter", props.options.frontmatter);
    out.set("emoji", props.options.emoji);
    out.set("html", props.options.html);
    out.set("size", double(props.typography.size));
    out.set("line_height", double(props.typography.line_height));
    out.set("max_width", double(props.typography.max_width));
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
    out.options.gfm = props.boolean("gfm", true);
    out.options.obsidian = props.boolean("obsidian", true);
    out.options.math = props.boolean("math", true);
    out.options.frontmatter = props.boolean("frontmatter", true);
    out.options.emoji = props.boolean("emoji", true);
    out.options.html = props.boolean("html", true);
    out.typography.size = static_cast<float>(props.number("size", 0.0));
    out.typography.line_height = static_cast<float>(props.number("line_height", 1.6));
    out.typography.max_width = static_cast<float>(props.number("max_width", 0.0));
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