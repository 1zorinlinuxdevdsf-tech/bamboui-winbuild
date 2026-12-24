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
// Pure text renderers for the packaging artifacts derived from AppIdentity:
// freedesktop .desktop, AppStream metainfo.xml, Win32 .rc and macOS Info.plist.

#include <bamboo/platform/desktop/AppIdentity.hpp>

#include <string>
#include <string_view>

namespace bamboo::desktop {

// Desktop Entry spec quoting/escaping helpers (exposed for tests/tools).
[[nodiscard]] std::string desktop_escape_string(std::string_view value);
[[nodiscard]] std::string desktop_exec_argument(std::string_view arg);
[[nodiscard]] std::string desktop_exec_line(const DesktopOptions& desktop,
                                            const std::vector<std::string>& args);

// Renders <app_id>.desktop. `managed_marker` adds the X-Bamboo-Managed keys
// used by per-user installs to refuse overwriting foreign files.
[[nodiscard]] std::string render_desktop_entry(const AppIdentity& identity,
                                               bool managed_marker = false);

// AppStream basic metainfo. `managed_marker` adds the XML ownership comment.
[[nodiscard]] std::string render_metainfo_xml(const AppIdentity& identity,
                                              bool managed_marker = false);

// Windows resource script (ICON + VERSIONINFO); icon file is relative.
[[nodiscard]] std::string render_win32_rc(const AppIdentity& identity,
                                          std::string_view icon_relative_path = "icon.ico");

// macOS bundle Info.plist.
[[nodiscard]] std::string render_info_plist(const AppIdentity& identity);

// AppStream category/component id helper and version tuple helper (exposed).
[[nodiscard]] std::string appstream_component_id(const AppIdentity& identity);
[[nodiscard]] std::string version_tuple(std::string_view version);

// Recipe templates that reuse the generated artifacts (data-driven).
[[nodiscard]] std::string render_flatpak_manifest(const AppIdentity& identity);
[[nodiscard]] std::string render_snapcraft_yaml(const AppIdentity& identity);

} // namespace bamboo::desktop
