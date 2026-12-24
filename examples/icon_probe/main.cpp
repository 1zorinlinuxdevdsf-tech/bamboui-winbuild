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

// BamboUI · IconProbe
//
// Test bench for the app identity + window icon system. The identity comes
// from the embedded app_identity.generated.cpp (CMake bamboo_app_metadata),
// not from hardcoded values in this file.

#include <bamboo/bamboo.hpp>
#include <bamboo/components/button/ButtonApi.hpp>
#include <bamboo/platform/desktop/AppManifest.hpp>
#include <bamboo/platform/desktop/AppIdentity.hpp>
#include <bamboo/platform/desktop/IconImage.hpp>

#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <memory>
#include <string>
#include <vector>

using namespace bamboo;

namespace {

desktop::AppIcon g_alt_icon{};
bool g_alt_loaded = false;

std::string find_alt_icon_path() {
#ifdef BAMBOO_ICON_PROBE_ASSETS_DIR
    {
        const std::filesystem::path p =
            std::filesystem::path(BAMBOO_ICON_PROBE_ASSETS_DIR) / "icon-alt.png";
        if (std::filesystem::exists(p)) return p.string();
    }
#endif
    for (const char* candidate : {"examples/icon_probe/assets/icon-alt.png",
                                  "assets/icon-alt.png"}) {
        if (std::filesystem::exists(candidate)) return candidate;
    }
    return {};
}

void load_alt_icon(const desktop::AppIdentity& identity) {
    g_alt_loaded = false;
    const std::string path = find_alt_icon_path();
    if (path.empty()) return;
    desktop::IconBitmap master;
    std::string err;
    if (!desktop::load_png_bitmap_file(path, master, &err)) {
        std::fprintf(stderr, "IconProbe: alt icon: %s\n", err.c_str());
        return;
    }
    g_alt_icon = desktop::AppIcon{};
    g_alt_icon.name = identity.icon.name + ".alt";
    for (const auto& bitmap : identity.icon.bitmaps) {
        if (bitmap.width == master.width && bitmap.height == master.height) {
            g_alt_icon.bitmaps.push_back(master);
            continue;
        }
        desktop::IconBitmap resized =
            desktop::resize_icon_bitmap(master, bitmap.width, &err);
        if (resized.valid()) g_alt_icon.bitmaps.push_back(std::move(resized));
    }
    g_alt_loaded = !g_alt_icon.bitmaps.empty();
}

Element info_row(const char* label, const std::string& value) {
    return row().gap_3().items_center().full_width()
        .child(text(label).text_size(13.0f).text_color(Theme::current().fg_muted)
                   .w(px(150.0f)))
        .child(text(value).text_size(13.0f).text_color(Theme::current().fg));
}

void toggle_window_icon(Ui& ui) {
    const desktop::AppIdentity* id = ui.app_identity();
    if (!id) return;
    const bool currently_alt = ui.state().get_bool("alt_icon", false);
    const bool next_alt = !currently_alt;
    const desktop::AppIcon& next = (next_alt && g_alt_loaded) ? g_alt_icon : id->icon;
    const bool ok = ui.set_window_icon(next);
    if (ok) ui.state().set_bool("alt_icon", next_alt);
    ui.state().set_string(
        "status",
        ok ? (next_alt ? "set_window_icon: alternate icon applied (T / button)"
                       : "set_window_icon: primary manifest icon applied (T / button)")
           : "set_window_icon was rejected by the platform backend (see log)");
}

Element build_view(Ui& ui) {
    // Global shortcut for the test bench: T toggles the live window icon.
    if (!ui.state().get_bool("toggle_key_registered", false)) {
        ui.add_global_key_handler([&ui](const GlobalKeyEvent& event) {
            if (event.pressed() && event.key == 'T' && !event.ctrl() &&
                !event.alt() && !event.super()) {
                toggle_window_icon(ui);
                return KeyResult{true, true};
            }
            return KeyResult{};
        });
        ui.state().set_bool("toggle_key_registered", true);
    }
    const desktop::AppIdentity* identity = ui.app_identity();
    const desktop::AppIcon* current = ui.window_icon();
    const Theme& t = ui.theme();

    std::string status = ui.state().get_string(
        "status", g_alt_loaded ? "Two icons loaded: use the button to toggle"
                               : "Primary icon active");
    std::string identity_id = identity ? identity->app_id : "(none)";
    std::string wm_class = identity ? desktop::resolved_wm_class(*identity) : "(none)";
    std::string desktop_file = identity ? desktop::desktop_file_name(identity->app_id) : "";
    std::string backend(ui.desktop_backend_name());
    if (backend.empty()) backend = "none";
    std::string icon_name = identity ? desktop::resolved_icon_name(*identity) : "";
    size_t icon_count = current ? current->bitmaps.size() : 0;

    auto button = [&](std::string label, std::function<void()> on_click) {
        button::ButtonProps props;
        props.value = std::move(label);
        props.fit_content = true;
        props.height = 36.0f;
        props.size = 13.0f;
        return button::build(props).on_click(std::move(on_click));
    };

    Element toggle = button("Toggle window icon (T)", [&ui] { toggle_window_icon(ui); });

    Element install = button("Install desktop integration", [&ui] {
        const desktop::AppIdentity* id = ui.app_identity();
        if (!id) return;
        std::string error;
        const bool ok = App::install_desktop_integration(*id, &error);
        ui.state().set_string(
            "status",
            ok ? "Installed .desktop + icons + metainfo under $XDG_DATA_HOME"
               : "install_desktop_integration failed: " + error);
    });

    Element remove = button("Remove desktop integration", [&ui] {
        const desktop::AppIdentity* id = ui.app_identity();
        if (!id) return;
        std::string error;
        const bool ok = App::remove_desktop_integration(id->app_id, &error);
        ui.state().set_string(
            "status",
            ok ? "Removed user desktop integration for " + id->app_id
               : "remove_desktop_integration failed: " + error);
    });

    return col().flex_col().gap_5().p_8().full_width().h(pct(100.0f)).bg(t.bg).rounded_xl()
        .child(text("IconProbe").text_size(26.0f).font_weight(700.0f)
                   .text_color(t.fg))
        .child(text("app.bamboo.json → runtime identity → window hints + icon (T toggles)")
                   .text_size(13.0f).text_color(t.fg_muted))
        .child(col().flex_col().gap_2().p_5().rounded_lg().bg(t.surface)
                   .border(1.0f, t.border).full_width()
            .child(info_row("App id", identity_id))
            .child(info_row("WM_CLASS / StartupWMClass", wm_class))
            .child(info_row("Desktop file", desktop_file))
            .child(info_row("Icon theme name", icon_name))
            .child(info_row("Backend", backend))
            .child(info_row("Active icon sizes", std::to_string(icon_count)))
            .child(info_row("Alternate icon", g_alt_loaded ? "loaded (icon-alt.png)"
                                                            : "missing")))
        .child(row().flex_row().gap_3().items_center()
            .child(toggle)
            .child(install)
            .child(remove))
        .child(text(status).text_size(13.0f).text_color(t.fg_muted));
}

Theme probe_theme() {
    Theme t = Theme::dark();
    t.bg = rgb(0x0B1220);
    t.surface = rgb(0x111B2E);
    t.surface_alt = rgb(0x17243C);
    t.fg = rgb(0xE8EEF8);
    t.fg_muted = rgb(0x94A3B8);
    t.border = rgb(0x24344F);
    t.primary = rgb(0x34D399);
    t.primary_fg = rgb(0x06281E);
    return t;
}

} // namespace

int main(int argc, char** argv) {
    bool install_only = false;
    bool remove_only = false;
    bool start_alt = false;
    for (int i = 1; i < argc; ++i) {
        const std::string arg = argv[i];
        if (arg == "--install-desktop") install_only = true;
        else if (arg == "--remove-desktop") remove_only = true;
        else if (arg == "--toggle-icon") start_alt = true;
    }

    const desktop::AppIdentity* identity = desktop::embedded_app_identity();
    if (!identity || !identity->valid()) {
        std::fprintf(stderr,
                     "IconProbe: no embedded identity (build with "
                     "bamboo_app_metadata(... EMBED_RUNTIME_IDENTITY))\n");
        return 1;
    }

    if (install_only || remove_only) {
        std::string error;
        const bool ok = install_only
                            ? App::install_desktop_integration(*identity, &error)
                            : App::remove_desktop_integration(identity->app_id, &error);
        if (!ok) {
            std::fprintf(stderr, "IconProbe: %s\n", error.c_str());
            return 1;
        }
        std::printf("IconProbe: %s desktop integration for %s\n",
                    install_only ? "installed" : "removed", identity->app_id.c_str());
        return 0;
    }

    load_alt_icon(*identity);

    WindowOptions options;
    options.title = "IconProbe · " + identity->desktop.name;
    options.width = 820;
    options.height = 600;
    options.vsync = false;
    options.native_titlebar = true;
    options.app = *identity;
    if (start_alt && g_alt_loaded) options.app.icon = g_alt_icon;

    return App::run(options, probe_theme(), build_view);
}
