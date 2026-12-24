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
// App identity + window icon model shared by runtime, CMake metadata and the
// standalone iconpack tool. One manifest (app.bamboo.json) is the single source
// of truth: app_id derives the desktop file name, Icon=, StartupWMClass,
// WM_CLASS, Wayland app_id, hicolor icon files and the Windows AppUserModelID.

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace bamboo::desktop {

struct IconBitmap {
    int width = 0;
    int height = 0;
    // Top-down RGBA8 pixels, width * height * 4 bytes.
    std::vector<std::uint8_t> rgba;

    [[nodiscard]] bool valid() const {
        return width > 0 && height > 0 &&
               rgba.size() == std::size_t(width) * std::size_t(height) * 4u;
    }
};

struct AppIcon {
    // Icon theme name (defaults to the app id; manifest icon.name overrides it).
    std::string name;
    // Multi-scale RGBA bitmaps sorted by width.
    std::vector<IconBitmap> bitmaps;
    // Optional SVG source path (build/project tree) and contents.
    std::string svg_path;
    std::string svg;
    // Optional symbolic SVG contents (monochrome variant for the symbolic dir).
    std::string symbolic_svg;
    // Optional platform container payloads.
    std::vector<std::uint8_t> ico;
    std::vector<std::uint8_t> icns;
};

struct DesktopAction {
    std::string id;
    std::string name;
    std::vector<std::string> args;
};

struct DesktopOptions {
    std::string name;
    std::string comment;
    std::string generic_name;
    std::vector<std::string> categories;
    std::vector<std::string> mime_types;
    std::vector<std::string> keywords;
    // Exec= command name/path and its default arguments (may contain field
    // codes such as %F/%U). Literal percent signs are escaped on render.
    std::string exec;
    std::vector<std::string> exec_args;
    std::vector<DesktopAction> actions;
    bool startup_notify = false;
    bool terminal = false;
    std::string version;
    std::string license;
    std::string homepage;
    std::string developer_name;
};

struct AppIdentity {
    std::string app_id;   // reverse-DNS / D-Bus well-known id, no .desktop
    std::string wm_class; // resolved X11 WM_CLASS + StartupWMClass (override or last id segment)
    AppIcon icon;
    DesktopOptions desktop;
    bool install_user_desktop = false;

    [[nodiscard]] bool valid() const { return !app_id.empty() && !wm_class.empty(); }
};

// Named defaults (no magic values in parsing or rendering code).
namespace defaults {
inline constexpr std::size_t max_app_id_length = 255;
inline constexpr int icon_size_min = 8;
inline constexpr int icon_size_max = 4096;
inline constexpr int master_icon_min = 16;
inline constexpr int master_icon_max = 4096;
inline constexpr bool startup_notify = false;
inline constexpr bool terminal = false;
inline constexpr bool install_user_desktop = false;
inline constexpr const char* version = "0.0.0";
// Manifest icon.sizes fallback: standard hicolor sizes used by the examples.
inline constexpr std::array<int, 7> icon_sizes{16, 24, 32, 48, 64, 128, 256};
// Runtime copy of icons for WM hints/ICO/ICNS.
inline constexpr int ico_max_size = 256;
inline constexpr const char* managed_marker_key = "X-Bamboo-Managed";
inline constexpr const char* managed_marker_value = "true";
inline constexpr const char* managed_xml_marker =
    "BambooUI desktop integration (managed)";
} // namespace defaults

// Pure derivation helpers.
[[nodiscard]] std::string derive_wm_class(std::string_view app_id);
[[nodiscard]] std::string resolved_wm_class(const AppIdentity& identity);
[[nodiscard]] std::string resolved_icon_name(const AppIdentity& identity);
[[nodiscard]] std::string desktop_file_name(std::string_view app_id);
[[nodiscard]] std::string metainfo_file_name(std::string_view app_id);
[[nodiscard]] bool valid_app_id(std::string_view app_id, std::string* reason = nullptr);
[[nodiscard]] bool valid_icon_name(std::string_view name, std::string* reason = nullptr);

// Hints applied before or at window creation (GLFW string hints, Win32 AUMID).
struct WindowIdentityHints {
    std::string x11_class_name;
    std::string x11_instance_name;
    std::string wayland_app_id;
    std::string win32_app_user_model_id;
    std::string desktop_file;
    std::string icon_name;
};
[[nodiscard]] WindowIdentityHints window_identity_hints(const AppIdentity& identity);

// Embedded identity registered by the CMake-generated translation unit
// (bamboo_app_metadata(<target> EMBED_RUNTIME_IDENTITY)). Apps that do not
// embed metadata get nullptr.
[[nodiscard]] const AppIdentity* embedded_app_identity();
void set_embedded_app_identity(const AppIdentity* identity);

} // namespace bamboo::desktop
