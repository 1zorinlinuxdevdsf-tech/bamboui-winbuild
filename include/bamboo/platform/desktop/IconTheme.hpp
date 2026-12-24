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
// XDG icon theme / desktop integration helpers: XDG base dirs, packaging
// detection, atomic owned installs under $XDG_DATA_HOME and removal.

#include <bamboo/platform/desktop/AppIdentity.hpp>

#include <string>
#include <vector>

namespace bamboo::desktop {

struct XdgPaths {
    std::string data_home;
    std::vector<std::string> data_dirs;
    std::string config_home;
    std::string cache_home;
};

// XDG Base Directory spec defaults when the environment variable is unset:
// $HOME/.local/share, $HOME/.config, $HOME/.cache, /usr/local/share:/usr/share.
[[nodiscard]] XdgPaths xdg_paths_from_env();
[[nodiscard]] std::string xdg_data_home_from_env();
[[nodiscard]] std::vector<std::string> xdg_data_dirs_from_env();

enum class PackagingEnvironment { None, Flatpak, Snap, AppImage };
[[nodiscard]] PackagingEnvironment detect_packaging_environment();
[[nodiscard]] const char* packaging_environment_name(PackagingEnvironment env);
// Human-readable reason if packaged (FLATPAK_ID / SNAP / APPIMAGE value).
[[nodiscard]] std::string packaging_environment_detail();

struct DesktopInstallOptions {
    bool force = false;         // overwrite unmanaged existing user files
    bool refresh_caches = true; // best-effort update-desktop-database / icon cache
    bool allow_packaged = false; // write even inside Flatpak/Snap/AppImage
};

struct DesktopInstallResult {
    bool ok = false;
    bool skipped = false; // true when a packaging environment suppressed $HOME writes
    std::string message;
    std::vector<std::string> files; // installed/removed absolute paths
};

// Installs .desktop, hicolor PNGs/SVGs and metainfo.xml under the user's
// XDG data home. Atomic (tmp+rename), idempotent, refuses to overwrite files
// not owned by BamboUI unless options.force is set. Under Flatpak/Snap/AppImage
// it is a no-op (skipped=true) unless options.allow_packaged is set.
DesktopInstallResult install_desktop_integration(
    const AppIdentity& identity,
    const DesktopInstallOptions& options = {});

DesktopInstallResult remove_desktop_integration(
    const std::string& app_id,
    const DesktopInstallOptions& options = {});

// Relative paths (under hicolor) the icons are installed at. Exposed for
// tests/tools; derived from resolved_icon_name(identity).
[[nodiscard]] std::vector<std::string> hicolor_icon_relpaths(const AppIdentity& identity);

// The marker string checked for ownership of an existing managed .desktop.
[[nodiscard]] bool desktop_entry_is_managed(std::string_view content);

} // namespace bamboo::desktop
