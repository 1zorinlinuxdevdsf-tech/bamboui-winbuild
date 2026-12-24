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

#include "TitlebarUi.hpp"

#include <bamboo/anim/Motion.hpp>
#include <bamboo/component/entry.hpp>
#include <bamboo/components/icon/IconApi.hpp>
#include <bamboo/components/titlebar/TitlebarApi.hpp>
#include <bamboo/components/titlebar/TitlebarTypes.hpp>
#include <bamboo/ui/element.hpp>
#include <bamboo/ui/theme.hpp>
#include <bamboo/components/overlay/OverlaySyntax.hpp>

#include <algorithm>
#include <cstdlib>
#include <filesystem>
#include <functional>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

namespace fs = std::filesystem;

namespace bamboo::titlebar::ui {

namespace {

// Fast, non-recursive lookup of a system icon file. We probe a small set of
// well-known directories derived from the active icon theme (gsettings) plus
// the standard fallbacks, so loading never scans /usr/share/icons recursively.
std::string g_icon_theme;

std::string detect_icon_theme() {
    if (!g_icon_theme.empty()) return g_icon_theme;
    // Try gsettings (fast). Linux only: no gsettings elsewhere.
#if defined(__linux__)
    FILE* p = popen("gsettings get org.gnome.desktop.interface icon-theme 2>/dev/null", "r");
    if (p) {
        char buf[256];
        if (fgets(buf, sizeof(buf), p)) {
            std::string s(buf);
            // strip quotes and whitespace
            std::string out;
            for (char c : s) if (c != '\'' && c != '"' && c != '\n' && c != '\r') out += c;
            // trim
            while (!out.empty() && (out.front() == ' ' || out.front() == '\t')) out.erase(out.begin());
            while (!out.empty() && (out.back() == ' ' || out.back() == '\t')) out.pop_back();
            if (!out.empty()) { g_icon_theme = out; pclose(p); return g_icon_theme; }
        }
        pclose(p);
    }
#endif
    g_icon_theme = "Adwaita";
    return g_icon_theme;
}

std::vector<std::string> candidate_dirs() {
    std::vector<std::string> dirs;
    std::string theme = detect_icon_theme();
    const char* home = std::getenv("HOME");
    std::string h = home ? home : "";
    // Theme-specific roots. The owned vector keeps the two $HOME paths alive
    // for the whole loop; storing c_str() temporaries in an initializer list
    // left dangling pointers as soon as the range initializer ended.
    const std::vector<std::string> roots = {
        "/usr/share/icons", "/usr/local/share/icons", h + "/.local/share/icons",
        h + "/.icons"};
    for (const std::string& root : roots) {
        std::string r(root);
        // common sub-contexts
        for (const char* sub : {"scalable/actions", "scalable/ui", "symbolic/ui", "symbolic/actions", "16x16/actions", "22x22/actions", "24x24/actions"}) {
            dirs.push_back(r + "/" + theme + "/" + sub);
        }
    }
    // Fallbacks.
    for (const char* th : {"Adwaita", "hicolor", "gnome"}) {
        for (const char* root : {"/usr/share/icons", "/usr/local/share/icons"}) {
            for (const char* sub : {"scalable/actions", "scalable/ui", "symbolic/ui", "symbolic/actions", "16x16/actions"}) {
                dirs.push_back(std::string(root) + "/" + th + "/" + sub);
            }
        }
    }
    return dirs;
}

std::string find_system_icon(const std::string& base) {
    static std::vector<std::string> dirs = candidate_dirs();
    // possible filenames
    std::vector<std::string> names = {base + "-symbolic.svg", base + ".svg", base + "-symbolic-rtl.svg"};
    for (const auto& d : dirs) {
        for (const auto& n : names) {
            fs::path p = fs::path(d) / n;
            std::error_code ec;
            if (fs::is_regular_file(p, ec)) return p.string();
        }
    }
    return {};
}

} // namespace

Element build(const TitlebarProps& props) {
    const Theme& t = Theme::current();
    const bamboo::Color bar_bg = !props.background.empty()
        ? bamboo::overlay::syntax::parse_color(props.background, t.surface_alt)
        : t.surface_alt;
    const bamboo::Color fg = !props.text_color.empty()
        ? bamboo::overlay::syntax::parse_color(props.text_color, t.fg)
        : t.fg;
    Element bar = div().flex().items_center().h(px(props.height)).w(pct(100.0f));
    bar.bg(bar_bg);

    Element drag = div().flex().items_center().grow(1.0f).basis(px(0.0f)).h(pct(100.0f)).px(12.0f).bg(colors::transparent);
    if (!props.title.empty()) {
        bamboo::Color tc = fg;
        if (!props.text_color.empty()) tc = bamboo::overlay::syntax::parse_color(props.text_color, tc);
        drag.child(text(props.title).text_size(13.0f).text_color(tc).line_clamp(1).text_wrap(TextWrap::NoWrap));
    }
    bar.child(drag);

    return bar;
}

Element build(Ui& ui, const TitlebarProps& props) {
    const Theme& t = ui.theme();
    const bamboo::Color bar_bg = !props.background.empty()
        ? bamboo::overlay::syntax::parse_color(props.background, t.surface_alt)
        : t.surface_alt;
    const bamboo::Color fg = !props.text_color.empty()
        ? bamboo::overlay::syntax::parse_color(props.text_color, t.fg)
        : t.fg;
    Element bar = div().flex().items_center().h(px(props.height)).w(pct(100.0f));
    bar.bg(bar_bg);

    // Tres secciones del mismo ancho: asi el contenido central (selector de
    // proyectos) queda centrado respecto de la ventana, no del hueco que dejan
    // el boton de menu y los controles de ventana a los costados.
    auto section = []() {
        return div().flex().items_center().h(pct(100.0f))
                    .grow(1.0f).basis(px(0.0f)).min_w(px(0.0f));
    };
    Element left = section();
    Element middle = section();
    Element right = section();
    middle.justify_center();
    right.justify_end();

    // Arrastre de ventana en el hueco libre de una seccion; los controles
    // hijos (botones, selector) siguen recibiendo el clic.
    auto draggable = [&ui](Element& node) {
        node.drag_item("window");
        node.on_drag_start([&ui]() { ui.window_start_drag(); });
    };

    // Left app chrome (menu button and friends) is supplied by the app: the
    // engine provides the bar and its drag surface, never the appearance.
    if (props.render_left) {
        Element custom_left = props.render_left(ui);
        if (custom_left.valid()) left.child(custom_left);
    }

    if (!props.title.empty()) {
        bamboo::Color tc = fg;
        if (!props.text_color.empty()) tc = bamboo::overlay::syntax::parse_color(props.text_color, tc);
        Element title_el = text(props.title).text_size(13.0f).text_color(tc).ellipsis();
        title_el.min_w(px(0.0f)).px(8.0f);
        left.child(title_el);
    }
    draggable(left);
    bar.child(left);

    // Optional interactive content (workspace selector and friends), centred in
    // the bar: the widget keeps its own size instead of being stretched.
    if (props.render_center) {
        Element center = props.render_center(ui);
        if (center.valid()) middle.child(center);
    }
    draggable(middle);
    bar.child(middle);

    // Hueco arrastrable que empuja los controles de ventana al borde derecho.
    Element spacer = div().flex().items_center().grow(1.0f).basis(px(0.0f)).h(pct(100.0f));
    draggable(spacer);
    right.child(spacer);

    // Hardcoded fallback SVGs.
    constexpr const char* kMinSvg =
        R"(<svg xmlns="http://www.w3.org/2000/svg" width="10" height="10" viewBox="0 0 10 10"><path d="M0 5h10" stroke="currentColor" stroke-width="1.2"/></svg>)";
    constexpr const char* kMaxSvg =
        R"(<svg xmlns="http://www.w3.org/2000/svg" width="10" height="10" viewBox="0 0 10 10"><rect x="0.5" y="0.5" width="9" height="9" fill="none" stroke="currentColor" stroke-width="1.2"/></svg>)";
    constexpr const char* kRestoreSvg =
        R"(<svg xmlns="http://www.w3.org/2000/svg" width="10" height="10" viewBox="0 0 10 10"><rect x="2" y="0.5" width="7.5" height="7.5" fill="none" stroke="currentColor" stroke-width="1.2"/><rect x="0.5" y="2" width="7.5" height="7.5" fill="none" stroke="currentColor" stroke-width="1.2"/></svg>)";
    constexpr const char* kCloseSvg =
        R"(<svg xmlns="http://www.w3.org/2000/svg" width="10" height="10" viewBox="0 0 10 10"><path d="M0 0l10 10M10 0L0 10" stroke="currentColor" stroke-width="1.2"/></svg>)";

// Caption symbols copied 1:1 from Chromium's Windows11IconPainter
    // (chrome/browser/ui/views/frame/windows_icon_painter.cc, the same
    // painter Electron uses): 10px symbol rect, 1px stroke kept inside
    // the rect (inset by half stroke), maximize/restore corners rounded
    // at 1.5px, restore separation 2px with the Win11 clip. This is
    // what makes them read as the OS glyphs instead of generic shapes.
    constexpr const char* kWinMinSvg =
        R"(<svg xmlns="http://www.w3.org/2000/svg" width="10" height="10" viewBox="0 0 10 10"><path d="M0 5h10" stroke="currentColor" fill="none"/></svg>)";
    constexpr const char* kWinMaxSvg =
        R"(<svg xmlns="http://www.w3.org/2000/svg" width="10" height="10" viewBox="0 0 10 10"><rect x="0.5" y="0.5" width="9" height="9" rx="1.5" fill="none" stroke="currentColor"/></svg>)";
    constexpr const char* kWinRestoreSvg =
        R"(<svg xmlns="http://www.w3.org/2000/svg" width="10" height="10" viewBox="0 0 10 10"><path d="M2.5 9.5h5a1.5 1.5 0 0 0 1.5-1.5V3" fill="none" stroke="currentColor"/><path d="M9 9V3.5A1.5 1.5 0 0 0 7.5 2H2.5" fill="none" stroke="currentColor"/><path d="M2 5.5V2h3.5" fill="none" stroke="currentColor"/></svg>)";
    constexpr const char* kWinCloseSvg =
        R"(<svg xmlns="http://www.w3.org/2000/svg" width="10" height="10" viewBox="0 0 10 10"><path d="M0 0l10 10M10 0L0 10" stroke="currentColor" fill="none"/></svg>)";
    auto make_icon = [&](const std::string& base, float sz) -> Element {
#if defined(_WIN32)
        const char* os_svg = nullptr;
        if (base == "window-minimize") os_svg = kWinMinSvg;
        else if (base == "window-maximize") os_svg = kWinMaxSvg;
        else if (base == "window-restore") os_svg = kWinRestoreSvg;
        else if (base == "window-close") os_svg = kWinCloseSvg;
        if (os_svg) {
            Element e = icon::set(os_svg).size(sz);
            e.icon_tint(fg);
            return e;
        }
#endif
        std::string path = find_system_icon(base);
        if (!path.empty()) {
            // Read and normalize the SVG: replace hardcoded fills/strokes with
            // white so the tint (theme fg) produces a visible, correctly
            // colored icon instead of multiplying a dark fill.
            std::ifstream f(path);
            std::stringstream ss;
            ss << f.rdbuf();
            std::string svg = ss.str();
            // replace fill/stroke color attributes with white
            // simple regex-like replacement
            auto replace_attr = [&](const std::string& attr) {
                size_t pos = 0;
                while ((pos = svg.find(attr, pos)) != std::string::npos) {
                    size_t q1 = svg.find('"', pos);
                    if (q1 == std::string::npos) break;
                    size_t q2 = svg.find('"', q1 + 1);
                    if (q2 == std::string::npos) break;
                    svg.replace(q1 + 1, q2 - q1 - 1, "white");
                    pos = q2 + 1;
                }
            };
            replace_attr("fill=");
            replace_attr("stroke=");
            bamboo::icon::IconProps ip;
            ip.name = svg; // raw SVG
            ip.size = sz;
            ip.color = "";
            Element e = icon::build(ip);
            e.icon_tint(fg);
            return e;
        }
        const char* svg = kMinSvg;
        if (base == "window-maximize") svg = kMaxSvg;
        else if (base == "window-restore") svg = kRestoreSvg;
        else if (base == "window-close") svg = kCloseSvg;
        Element e = icon::set(svg).size(sz);
        e.icon_tint(fg);
        return e;
    };

    auto window_btn = [&](const std::string& base, std::function<void()> cb, bool danger = false) {
        Element btn = div().flex().items_center().justify_center().w(px(46.0f)).h(pct(100.0f));
#if defined(_WIN32)
        // Chromium/Electron caption glyphs are a 10px symbol (1px stroke)
        // centred in the button; nanosvg scales the stroke with the symbol.
        btn.child(make_icon(base, 10.0f));
#else
        btn.child(make_icon(base, 16.0f));
#endif
        Style hs = btn.style();
        // Electron's WinCaptionButton paints the hover as the symbol colour
        // at 10% alpha (pressed: 20%; BamboUI has no pressed style yet) and
        // the close hover as solid #E81123.
        if (danger) {
#if defined(_WIN32)
            hs.bg = rgb(0xE81123);
#else
            hs.bg = t.danger;
#endif
        } else {
            hs.bg = with_alpha(fg, 26.0f / 255.0f);
        }
        btn.hover_style(hs);
        const std::string hover_clip(ui.components().animation("titlebar", "btn_hover"));
        if (!hover_clip.empty()) {
            anim::motion_hover(ui, btn, "titlebar", "btn_hover", hover_clip);
        }
        if (cb) btn.on_click(std::move(cb));
        return btn;
    };

    // Caption buttons are drawn by the app on every platform. The window
    // is frameless (GLFW_DECORATED=false when native_titlebar is off), so
    // Windows paints no caption of its own: reserving the rect and drawing
    // nothing left an invisible, unclickable hole — the exact failure the
    // WCO subclass also had in the VM. Electron's titleBarOverlay does the
    // same thing done here: paint the glyphs with Chromium's painter
    // geometry (make_icon) and take the clicks as client-area input.
    if (props.show_minimize) right.child(window_btn("window-minimize", [&ui]() { ui.window_minimize(); }));
    if (props.show_maximize) {
        const bool maximized = ui.window_is_maximized();
        right.child(window_btn(maximized ? "window-restore" : "window-maximize", [&ui]() { ui.window_maximize(); }));
    }
    if (props.show_close) right.child(window_btn("window-close", [&ui]() { ui.window_close(); }, true));
    bar.child(right);

    return bar;
}

} // namespace bamboo::titlebar::ui

namespace {

using namespace bamboo;

titlebar::TitlebarProps to_titlebar_props(const Props& props) {
    titlebar::TitlebarProps out;
    out.title = props.string("title", out.title);
    out.height = static_cast<float>(props.number("height", out.height));
    out.show_minimize = props.boolean("show_minimize", out.show_minimize);
    out.show_maximize = props.boolean("show_maximize", out.show_maximize);
    out.show_close = props.boolean("show_close", out.show_close);
    return out;
}

Element build_titlebar(Ui& ui, const Props& props) {
    return titlebar::ui::build(ui, to_titlebar_props(props));
}

} // namespace

BAMBOO_COMPONENT_ENTRY(titlebar, build_titlebar)