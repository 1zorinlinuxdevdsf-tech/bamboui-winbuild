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

#include <bamboo/platform/desktop/DesktopEntry.hpp>

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <filesystem>
#include <sstream>

namespace bamboo::desktop {
namespace {

constexpr const char* kDesktopEntrySpecVersion = "1.0";
constexpr const char* kAppStreamMetadataLicense = "CC0-1.0";
constexpr const char* kAppStreamContentRating = "oars-1.1";
constexpr const char* kPlistIconFile = "icon.icns";

std::string xml_escape(std::string_view input) {
    std::string out;
    out.reserve(input.size());
    for (char c : input) {
        switch (c) {
        case '&': out += "&amp;"; break;
        case '<': out += "&lt;"; break;
        case '>': out += "&gt;"; break;
        case '"': out += "&quot;"; break;
        case '\'': out += "&apos;"; break;
        default: out.push_back(c); break;
        }
    }
    return out;
}

std::string rc_escape(std::string_view input) {
    std::string out;
    out.reserve(input.size());
    for (char c : input) {
        if (c == '\\') out += "\\\\";
        else if (c == '"') out += "\\\"";
        else if (c == '\n' || c == '\r') out.push_back(' ');
        else out.push_back(c);
    }
    return out;
}

std::string yaml_single_quote(std::string_view input) {
    std::string out = "'";
    for (char c : input) {
        if (c == '\'') out += "''";
        else if (c == '\n' || c == '\r') out.push_back(' ');
        else out.push_back(c);
    }
    out.push_back('\'');
    return out;
}

std::string exec_basename(std::string_view exec) {
    const std::filesystem::path p{std::string(exec)};
    const std::string name = p.filename().string();
    return name.empty() ? std::string(exec) : name;
}

std::string sanitize_token(std::string_view input) {
    std::string out;
    bool last_dash = false;
    for (char c : input) {
        const unsigned char uc = static_cast<unsigned char>(c);
        if (std::isalnum(uc)) {
            out.push_back(static_cast<char>(std::tolower(uc)));
            last_dash = false;
        } else if (!out.empty() && !last_dash) {
            out.push_back('-');
            last_dash = true;
        }
    }
    while (!out.empty() && out.back() == '-') out.pop_back();
    if (out.empty()) out = "app";
    return out;
}

bool is_exec_reserved(char c) {
    switch (c) {
    case ' ':
    case '\t':
    case '\n':
    case '\r':
    case '"':
    case '\'':
    case '\\':
    case '>':
    case '<':
    case '~':
    case '|':
    case '&':
    case ';':
    case '$':
    case '*':
    case '?':
    case '#':
    case '(':
    case ')':
    case '`':
        return true;
    default:
        return false;
    }
}

bool is_field_code(char c) {
    switch (c) {
    case 'f':
    case 'F':
    case 'u':
    case 'U':
    case 'd':
    case 'D':
    case 'n':
    case 'N':
    case 'i':
    case 'c':
    case 'k':
    case 'v':
    case 'm':
        return true;
    default:
        return false;
    }
}

std::string escape_field_codes(std::string_view arg) {
    std::string out;
    out.reserve(arg.size());
    for (std::size_t i = 0; i < arg.size(); ++i) {
        if (arg[i] != '%') {
            out.push_back(arg[i]);
            continue;
        }
        if (i + 1 < arg.size()) {
            const char next = arg[i + 1];
            if (is_field_code(next)) {
                out.push_back('%');
                out.push_back(next);
                ++i;
                continue;
            }
            if (next == '%') {
                out += "%%";
                ++i;
                continue;
            }
        }
        // Literal percent must be doubled per the Desktop Entry spec.
        out += "%%";
    }
    return out;
}

} // namespace

std::string desktop_escape_string(std::string_view value) {
    std::string out;
    out.reserve(value.size() + 8);
    for (char c : value) {
        switch (c) {
        case '\\': out += "\\\\"; break;
        case '\n': out += "\\n"; break;
        case '\r': out += "\\r"; break;
        case '\t': out += "\\t"; break;
        default: out.push_back(c); break;
        }
    }
    return out;
}

std::string desktop_exec_argument(std::string_view arg) {
    std::string escaped = escape_field_codes(arg);
    bool needs_quotes = escaped.empty();
    for (char c : escaped) {
        if (is_exec_reserved(c)) {
            needs_quotes = true;
            break;
        }
    }
    if (!needs_quotes) return escaped;
    std::string quoted = "\"";
    for (char c : escaped) {
        if (c == '"' || c == '`' || c == '$' || c == '\\') quoted.push_back('\\');
        quoted.push_back(c);
    }
    quoted.push_back('"');
    return quoted;
}

std::string desktop_exec_line(const DesktopOptions& desktop,
                              const std::vector<std::string>& args) {
    std::string out = desktop_exec_argument(desktop.exec);
    for (const auto& arg : args) {
        out.push_back(' ');
        out += desktop_exec_argument(arg);
    }
    return out;
}

std::string render_desktop_entry(const AppIdentity& identity, bool managed_marker) {
    const DesktopOptions& d = identity.desktop;
    const std::string icon_name = resolved_icon_name(identity);
    std::ostringstream out;
    out << "[Desktop Entry]\n";
    out << "Type=Application\n";
    out << "Version=" << kDesktopEntrySpecVersion << "\n";
    out << "Name=" << desktop_escape_string(d.name) << "\n";
    if (!d.generic_name.empty()) {
        out << "GenericName=" << desktop_escape_string(d.generic_name) << "\n";
    }
    out << "Comment=" << desktop_escape_string(d.comment) << "\n";
    out << "Exec=" << desktop_exec_line(d, d.exec_args) << "\n";
    out << "Icon=" << icon_name << "\n";
    out << "Terminal=" << (d.terminal ? "true" : "false") << "\n";
    out << "StartupNotify=" << (d.startup_notify ? "true" : "false") << "\n";
    out << "StartupWMClass=" << resolved_wm_class(identity) << "\n";
    if (!d.categories.empty()) {
        out << "Categories=";
        for (const auto& c : d.categories) out << c << ";";
        out << "\n";
    }
    if (!d.mime_types.empty()) {
        out << "MimeType=";
        for (const auto& m : d.mime_types) out << m << ";";
        out << "\n";
    }
    if (!d.keywords.empty()) {
        out << "Keywords=";
        for (std::size_t i = 0; i < d.keywords.size(); ++i) {
            if (i) out << ";";
            out << desktop_escape_string(d.keywords[i]);
        }
        out << ";\n";
    }
    if (!d.actions.empty()) {
        out << "Actions=";
        for (const auto& a : d.actions) out << a.id << ";";
        out << "\n";
    }
    if (managed_marker) {
        out << defaults::managed_marker_key << "=" << defaults::managed_marker_value << "\n";
    }
    for (const auto& action : d.actions) {
        out << "\n[Desktop Action " << action.id << "]\n";
        out << "Name=" << desktop_escape_string(action.name) << "\n";
        out << "Exec=" << desktop_exec_line(d, action.args) << "\n";
    }
    return out.str();
}

std::string appstream_component_id(const AppIdentity& identity) {
    return identity.app_id;
}

std::string render_metainfo_xml(const AppIdentity& identity, bool managed_marker) {
    const DesktopOptions& d = identity.desktop;
    const std::string icon_name = resolved_icon_name(identity);
    std::ostringstream out;
    out << "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n";
    if (managed_marker) {
        out << "<!-- " << defaults::managed_xml_marker << " -->\n";
    }
    out << "<component type=\"desktop-application\">\n";
    out << "  <id>" << xml_escape(appstream_component_id(identity)) << "</id>\n";
    out << "  <metadata_license>" << kAppStreamMetadataLicense << "</metadata_license>\n";
    if (!d.license.empty()) {
        out << "  <project_license>" << xml_escape(d.license) << "</project_license>\n";
    }
    out << "  <name>" << xml_escape(d.name) << "</name>\n";
    out << "  <summary>" << xml_escape(d.comment) << "</summary>\n";
    out << "  <description>\n    <p>" << xml_escape(d.comment) << "</p>\n  </description>\n";
    out << "  <launchable type=\"desktop-id\">"
        << xml_escape(desktop_file_name(identity.app_id)) << "</launchable>\n";
    out << "  <icon type=\"stock\">" << xml_escape(icon_name) << "</icon>\n";
    out << "  <provides>\n";
    out << "    <binary>" << xml_escape(exec_basename(d.exec)) << "</binary>\n";
    for (const auto& mime : d.mime_types) {
        out << "    <mediatype>" << xml_escape(mime) << "</mediatype>\n";
    }
    out << "  </provides>\n";
    if (!d.categories.empty()) {
        out << "  <categories>\n";
        for (const auto& category : d.categories) {
            out << "    <category>" << xml_escape(category) << "</category>\n";
        }
        out << "  </categories>\n";
    }
    if (!d.keywords.empty()) {
        out << "  <keywords>\n";
        for (const auto& keyword : d.keywords) {
            out << "    <keyword>" << xml_escape(keyword) << "</keyword>\n";
        }
        out << "  </keywords>\n";
    }
    if (!d.homepage.empty()) {
        out << "  <url type=\"homepage\">" << xml_escape(d.homepage) << "</url>\n";
    }
    if (!d.developer_name.empty()) {
        out << "  <developer_name>" << xml_escape(d.developer_name) << "</developer_name>\n";
    }
    out << "  <content_rating type=\"" << kAppStreamContentRating << "\"/>\n";
    out << "</component>\n";
    return out.str();
}

std::string version_tuple(std::string_view version) {
    std::vector<unsigned> parts(4, 0u);
    std::size_t part = 0;
    unsigned value = 0;
    bool in_number = false;
    for (char c : version) {
        if (c >= '0' && c <= '9') {
            value = value * 10u + unsigned(c - '0');
            in_number = true;
        } else if (c == '.') {
            if (part < 4) parts[part] = value;
            ++part;
            value = 0;
            in_number = false;
            if (part >= 4) break;
        } else if (in_number) {
            break;
        }
    }
    if (part < 4) parts[part] = value;
    std::ostringstream out;
    out << parts[0] << "," << parts[1] << "," << parts[2] << "," << parts[3];
    return out.str();
}

std::string render_win32_rc(const AppIdentity& identity, std::string_view icon_relative_path) {
    const DesktopOptions& d = identity.desktop;
    const std::string tuple = version_tuple(d.version);
    const std::string exec_name = exec_basename(d.exec);
    const std::string company = d.developer_name.empty() ? std::string(d.name) : d.developer_name;
    std::ostringstream out;
    out << "#include <winver.h>\n";
    out << "1 ICON \"" << rc_escape(icon_relative_path) << "\"\n\n";
    out << "VS_VERSION_INFO VERSIONINFO\n";
    out << " FILEVERSION " << tuple << "\n";
    out << " PRODUCTVERSION " << tuple << "\n";
    out << " FILEFLAGSMASK 0x3fL\n";
    out << " FILEFLAGS 0x0L\n";
    out << " FILEOS 0x40004L\n";
    out << " FILETYPE 0x1L\n";
    out << " FILESUBTYPE 0x0L\n";
    out << "BEGIN\n";
    out << "  BLOCK \"StringFileInfo\"\n";
    out << "  BEGIN\n";
    out << "    BLOCK \"040904b0\"\n";
    out << "    BEGIN\n";
    out << "      VALUE \"CompanyName\", \"" << rc_escape(company) << "\"\n";
    out << "      VALUE \"FileDescription\", \"" << rc_escape(d.comment) << "\"\n";
    out << "      VALUE \"FileVersion\", \"" << rc_escape(d.version) << "\"\n";
    out << "      VALUE \"InternalName\", \"" << rc_escape(d.name) << "\"\n";
    out << "      VALUE \"OriginalFilename\", \"" << rc_escape(exec_name) << "\"\n";
    out << "      VALUE \"ProductName\", \"" << rc_escape(d.name) << "\"\n";
    out << "      VALUE \"ProductVersion\", \"" << rc_escape(d.version) << "\"\n";
    out << "    END\n";
    out << "  END\n";
    out << "  BLOCK \"VarFileInfo\"\n";
    out << "  BEGIN\n";
    out << "    VALUE \"Translation\", 0x409, 1200\n";
    out << "  END\n";
    out << "END\n";
    return out.str();
}

std::string render_info_plist(const AppIdentity& identity) {
    const DesktopOptions& d = identity.desktop;
    const std::string exec_name = exec_basename(d.exec);
    std::ostringstream out;
    out << "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n";
    out << "<!DOCTYPE plist PUBLIC \"-//Apple//DTD PLIST 1.0//EN\" "
           "\"http://www.apple.com/DTDs/PropertyList-1.0.dtd\">\n";
    out << "<plist version=\"1.0\">\n<dict>\n";
    out << "  <key>CFBundleDevelopmentRegion</key>\n  <string>en</string>\n";
    out << "  <key>CFBundleDisplayName</key>\n  <string>" << xml_escape(d.name)
        << "</string>\n";
    out << "  <key>CFBundleExecutable</key>\n  <string>" << xml_escape(exec_name)
        << "</string>\n";
    out << "  <key>CFBundleIconFile</key>\n  <string>" << kPlistIconFile << "</string>\n";
    out << "  <key>CFBundleIdentifier</key>\n  <string>" << xml_escape(identity.app_id)
        << "</string>\n";
    out << "  <key>CFBundleInfoDictionaryVersion</key>\n  <string>6.0</string>\n";
    out << "  <key>CFBundleName</key>\n  <string>" << xml_escape(d.name) << "</string>\n";
    out << "  <key>CFBundlePackageType</key>\n  <string>APPL</string>\n";
    out << "  <key>CFBundleShortVersionString</key>\n  <string>"
        << xml_escape(d.version) << "</string>\n";
    out << "  <key>CFBundleVersion</key>\n  <string>" << xml_escape(d.version)
        << "</string>\n";
    out << "  <key>NSHighResolutionCapable</key>\n  <true/>\n";
    out << "  <key>NSPrincipalClass</key>\n  <string>NSApplication</string>\n";
    out << "</dict>\n</plist>\n";
    return out.str();
}

std::string render_flatpak_manifest(const AppIdentity& identity) {
    const DesktopOptions& d = identity.desktop;
    const std::string command = exec_basename(d.exec);
    std::ostringstream out;
    out << "# Generated from app.bamboo.json by bamboo_iconpack.\n";
    out << "app-id: " << yaml_single_quote(identity.app_id) << "\n";
    out << "runtime: org.freedesktop.Platform\n";
    out << "runtime-version: '24.08'\n";
    out << "sdk: org.freedesktop.Sdk\n";
    out << "command: " << yaml_single_quote(command) << "\n";
    out << "finish-args:\n";
    out << "  - --share=ipc\n";
    out << "  - --socket=fallback-x11\n";
    out << "  - --socket=wayland\n";
    out << "  - --device=dri\n";
    out << "modules:\n";
    out << "  - name: " << yaml_single_quote(sanitize_token(d.name)) << "\n";
    out << "    buildsystem: cmake-ninja\n";
    out << "    config-opts:\n";
    out << "      - -DCMAKE_BUILD_TYPE=Release\n";
    out << "    sources:\n";
    out << "      - type: dir\n";
    out << "        path: .\n";
    return out.str();
}

std::string render_snapcraft_yaml(const AppIdentity& identity) {
    const DesktopOptions& d = identity.desktop;
    const std::string exec_name = exec_basename(d.exec);
    const std::string snap_name = sanitize_token(identity.app_id);
    const std::string part_name = sanitize_token(d.name);
    std::ostringstream out;
    out << "# Generated from app.bamboo.json by bamboo_iconpack.\n";
    out << "name: " << yaml_single_quote(snap_name) << "\n";
    out << "base: core24\n";
    out << "confinement: strict\n";
    out << "grade: stable\n";
    out << "apps:\n";
    out << "  " << yaml_single_quote(exec_name) << ":\n";
    out << "    command: bin/" << exec_name << "\n";
    out << "    desktop: snap/gui/" << desktop_file_name(identity.app_id) << "\n";
    out << "    plugs:\n      - desktop\n      - x11\n      - wayland\n      - opengl\n";
    out << "parts:\n";
    out << "  " << yaml_single_quote(part_name) << ":\n";
    out << "    plugin: dump\n";
    out << "    source: .\n";
    return out.str();
}

} // namespace bamboo::desktop
