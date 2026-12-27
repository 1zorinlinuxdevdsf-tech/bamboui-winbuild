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

// Small shared primitives for the demonstration desktop apps. Every app owns
// its own palette, typography, layout and component styling; this header only
// holds things that never decide a look (text nodes, icons, rules, tooltips,
// focusable icon buttons and color parsing).

#pragma once

#include <bamboo/bamboo.hpp>
#include <bamboo/components/icon/IconApi.hpp>
#include <bamboo/components/text/TextApi.hpp>
#include <bamboo/components/tooltip/TooltipApi.hpp>
#include <bamboo/ui/cursor.hpp>
#include <node_modules/@proicons/react>

#include <cstdio>
#include <functional>
#include <initializer_list>
#include <string>
#include <string_view>

namespace pi = bamboo::icons::proicons;

namespace ui {

using namespace bamboo;

inline void register_fonts(std::initializer_list<const char*> files,
                           std::string_view default_family = {}) {
    for (const char* path : files) {
        if (path && *path) txt::api::load_font_file(path);
    }
    if (!default_family.empty()) txt::api::set_default_family(default_family);
}

inline Element label(std::string value, float size, Color color,
                     FontWeight weight = FontWeight::Regular,
                     float line_height = 1.3f, std::string_view family = {}) {
    Element e = text(std::move(value));
    e.text_size(size).text_color(color).font_weight(weight).leading(line_height)
        .text_selectable(false).disable_cursor(Cursor::IBeam);
    if (!family.empty()) e.font_family(family);
    return e;
}

inline Element icon_el(const icon::Icon& handle, float size,
                       std::string_view color = {}) {
    icon::IconBuilder b = icon::set(handle);
    b.size(size);
    if (!color.empty()) b.color(color);
    return b.build();
}

inline Element icon_el(const icon::Icon& handle, float size, const char* color) {
    return icon_el(handle, size, std::string_view(color ? color : ""));
}

inline Element icon_el(const icon::Icon& handle, float size, Color color) {
    char buf[10];
    std::snprintf(buf, sizeof(buf), "#%02X%02X%02X", int(color.r), int(color.g), int(color.b));
    return icon_el(handle, size, std::string_view(buf));
}

inline Element rule(Color color, float thickness = 1.0f) {
    return div().w(pct(100.0f)).h(px(thickness)).bg(color).shrink(0.0f);
}

inline void tip(Ui& ui, Element& el, std::string value, float delay = 0.25f) {
    tooltip::TooltipProps p;
    p.value = std::move(value);
    p.compact = true;
    p.delay = delay;
    tooltip::attach(ui, el, p, delay, 6.0f);
}

// Minimal square icon button whose paint is supplied by the app.
inline Element icon_btn(Ui& ui, const icon::Icon& glyph, std::string tip_text,
                        std::function<void()> on_click, Color icon_color,
                        Color hover_bg, float size = 32.0f, float radius = 8.0f,
                        float glyph_size = 16.0f, bool selected = false,
                        Color selected_bg = colors::transparent) {
    Element el = div()
                     .flex()
                     .items_center()
                     .justify_center()
                     .size(px(size), px(size))
                     .shrink(0.0f)
                     .rounded(radius)
                     .bg(selected ? selected_bg : colors::transparent)
                     .cursor(Cursor::Hand)
                     .disable_cursor(Cursor::IBeam);
    el.child(icon_el(glyph, glyph_size,
                     selected ? icon_color : icon_color));
    Style hover = el.style();
    hover.bg = hover_bg;
    el.hover_style(hover);
    if (on_click) el.on_click(std::move(on_click));
    if (!tip_text.empty()) tip(ui, el, std::move(tip_text), 0.3f);
    return el;
}

inline Color parse_hex(std::string_view text, Color fallback) {
    std::string v(text);
    if (!v.empty() && v[0] == '#') v.erase(0, 1);
    if (v.size() < 6) return fallback;
    unsigned long value = 0;
    for (int i = 0; i < 6; ++i) {
        const char c = v[size_t(i)];
        int d = -1;
        if (c >= '0' && c <= '9') d = c - '0';
        else if (c >= 'a' && c <= 'f') d = c - 'a' + 10;
        else if (c >= 'A' && c <= 'F') d = c - 'A' + 10;
        if (d < 0) return fallback;
        value = (value << 4) | unsigned(d);
    }
    return rgb(uint32_t(value));
}

inline Element pill(std::string value, Color bg, Color fg, float radius = 999.0f,
                    float pad_x = 10.0f, float pad_y = 4.0f, float size = 11.0f,
                    std::string_view family = {}, FontWeight weight = FontWeight::Medium) {
    return div()
        .flex()
        .items_center()
        .px(pad_x)
        .py(pad_y)
        .rounded(radius)
        .bg(bg)
        .child(label(std::move(value), size, fg, weight, 1.15f, family))
        .disable_cursor(Cursor::IBeam);
}

} // namespace ui