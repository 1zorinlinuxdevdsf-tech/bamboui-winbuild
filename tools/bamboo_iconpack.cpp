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

// bamboo_iconpack: build-time generator for app identity artifacts.
//
//   bamboo_iconpack validate --manifest <path>
//   bamboo_iconpack generate --manifest <path> --staging <dir>
//                            [--generated-cpp <file> --generated-header <file>]
//                            [--exec <override>]
//   bamboo_iconpack install-user --manifest <path> [--exec <override>]
//                            [--xdg-data-home <dir>] [--force] [--no-cache]
//   bamboo_iconpack remove-user --app-id <id> [--xdg-data-home <dir>] [--force]
//
// Everything is derived from assets/app.bamboo.json (single source of truth).

#include <bamboo/platform/desktop/AppIdentity.hpp>
#include <bamboo/platform/desktop/AppManifest.hpp>
#include <bamboo/platform/desktop/DesktopEntry.hpp>
#include <bamboo/platform/desktop/IconImage.hpp>
#include <bamboo/platform/desktop/IconTheme.hpp>

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

namespace fs = std::filesystem;
using namespace bamboo::desktop;

namespace {

constexpr std::array<int, 7> kIcnsFallbackSizes{16, 32, 64, 128, 256, 512, 1024};

void print_usage() {
    std::cout
        << "Usage:\n"
        << "  bamboo_iconpack validate --manifest <path>\n"
        << "  bamboo_iconpack generate --manifest <path> --staging <dir>\n"
        << "       [--generated-cpp <file>] [--generated-header <file>] [--exec <override>]\n"
        << "  bamboo_iconpack install-user --manifest <path> [--exec <override>]\n"
        << "       [--xdg-data-home <dir>] [--force] [--no-cache]\n"
        << "  bamboo_iconpack remove-user --app-id <id> [--xdg-data-home <dir>] [--force]\n";
}

bool write_file(const fs::path& path, const void* data, std::size_t size, std::string& err) {
    std::error_code ec;
    if (path.has_parent_path()) {
        fs::create_directories(path.parent_path(), ec);
        if (ec) {
            err = "cannot create directory " + path.parent_path().string() + ": " + ec.message();
            return false;
        }
    }
    std::ofstream file(path, std::ios::binary | std::ios::trunc);
    if (!file) {
        err = "cannot write " + path.string();
        return false;
    }
    if (size) file.write(static_cast<const char*>(data), std::streamsize(size));
    file.flush();
    if (!file) {
        err = "write failed for " + path.string();
        return false;
    }
    return true;
}

bool write_file(const fs::path& path, const std::string& text, std::string& err) {
    return write_file(path, text.data(), text.size(), err);
}

bool write_file(const fs::path& path, const std::vector<std::uint8_t>& bytes, std::string& err) {
    return write_file(path, bytes.data(), bytes.size(), err);
}

std::string cpp_escape(std::string_view text) {
    std::string out;
    out.reserve(text.size() + 8);
    for (unsigned char c : text) {
        switch (c) {
        case '\\': out += "\\\\"; break;
        case '"': out += "\\\""; break;
        case '\n': out += "\\n"; break;
        case '\r': out += "\\r"; break;
        case '\t': out += "\\t"; break;
        default:
            if (c < 0x20 || c >= 0x7f) {
                static const char* hex = "0123456789abcdef";
                out += "\\x";
                out.push_back(hex[(c >> 4) & 0xF]);
                out.push_back(hex[c & 0xF]);
            } else {
                out.push_back(static_cast<char>(c));
            }
            break;
        }
    }
    return out;
}

void append_cpp_string_vector(std::ostream& out, const std::string& field,
                              const std::vector<std::string>& values) {
    out << "  identity." << field << " = {";
    for (std::size_t i = 0; i < values.size(); ++i) {
        if (i) out << ", ";
        out << "\"" << cpp_escape(values[i]) << "\"";
    }
    out << "};\n";
}

void append_byte_array(std::ostream& out, const std::string& name,
                       const std::vector<std::uint8_t>& bytes) {
    out << "const unsigned char " << name << "[] = {\n";
    for (std::size_t i = 0; i < bytes.size(); ++i) {
        out << "  " << unsigned(bytes[i]) << ",";
        if ((i + 1) % 16 == 0) out << "\n";
    }
    if (!bytes.empty() && bytes.size() % 16 != 0) out << "\n";
    out << "};\n";
}

bool write_generated_sources(const AppIdentity& identity, const std::string& cpp_path,
                             const std::string& header_path, std::string& err) {
    const std::string icon_name = resolved_icon_name(identity);
    const std::string wm_class = resolved_wm_class(identity);
    if (!header_path.empty()) {
        std::ostringstream h;
        h << "// Generated by bamboo_iconpack from app.bamboo.json. Do not edit.\n";
        h << "#pragma once\n\n";
        h << "namespace bamboo::desktop::generated {\n";
        h << "inline constexpr const char* kAppId = \"" << cpp_escape(identity.app_id)
          << "\";\n";
        h << "inline constexpr const char* kWmClass = \"" << cpp_escape(wm_class)
          << "\";\n";
        h << "inline constexpr const char* kDesktopFile = \""
          << cpp_escape(desktop_file_name(identity.app_id)) << "\";\n";
        h << "inline constexpr const char* kIconName = \"" << cpp_escape(icon_name)
          << "\";\n";
        h << "inline constexpr const char* kName = \"" << cpp_escape(identity.desktop.name)
          << "\";\n";
        h << "inline constexpr const char* kVersion = \""
          << cpp_escape(identity.desktop.version) << "\";\n";
        h << "inline constexpr bool kEmbeddedRuntimeIdentity = true;\n";
        h << "} // namespace bamboo::desktop::generated\n";
        if (!write_file(header_path, h.str(), err)) return false;
    }
    if (cpp_path.empty()) return true;

    std::vector<std::vector<std::uint8_t>> icons;
    icons.reserve(identity.icon.bitmaps.size());
    for (const auto& bitmap : identity.icon.bitmaps) {
        std::vector<std::uint8_t> png;
        std::string png_err;
        if (!encode_png_bitmap(bitmap, png, &png_err)) {
            err = "generated identity: " + png_err;
            return false;
        }
        icons.push_back(std::move(png));
    }

    std::ostringstream c;
    c << "// Generated by bamboo_iconpack from app.bamboo.json. Do not edit.\n";
    c << "#include <bamboo/platform/desktop/AppIdentity.hpp>\n";
    c << "#include <bamboo/platform/desktop/IconImage.hpp>\n\n";
    c << "#include <cstdint>\n";
    c << "#include <utility>\n\n";
    c << "namespace bamboo::desktop {\nnamespace {\n\n";
    for (std::size_t i = 0; i < icons.size(); ++i) {
        append_byte_array(c, "kIconPng" + std::to_string(i), icons[i]);
    }
    c << "\nAppIdentity build_generated_identity() {\n";
    c << "  AppIdentity identity;\n";
    c << "  identity.app_id = \"" << cpp_escape(identity.app_id) << "\";\n";
    c << "  identity.wm_class = \"" << cpp_escape(wm_class) << "\";\n";
    c << "  identity.install_user_desktop = "
      << (identity.install_user_desktop ? "true" : "false") << ";\n";
    c << "  identity.desktop.name = \"" << cpp_escape(identity.desktop.name) << "\";\n";
    c << "  identity.desktop.comment = \"" << cpp_escape(identity.desktop.comment)
      << "\";\n";
    c << "  identity.desktop.generic_name = \""
      << cpp_escape(identity.desktop.generic_name) << "\";\n";
    append_cpp_string_vector(c, "desktop.categories", identity.desktop.categories);
    append_cpp_string_vector(c, "desktop.mime_types", identity.desktop.mime_types);
    append_cpp_string_vector(c, "desktop.keywords", identity.desktop.keywords);
    c << "  identity.desktop.exec = \"" << cpp_escape(identity.desktop.exec) << "\";\n";
    append_cpp_string_vector(c, "desktop.exec_args", identity.desktop.exec_args);
    c << "  identity.desktop.actions.clear();\n";
    for (const auto& action : identity.desktop.actions) {
        c << "  {\n    DesktopAction action;\n";
        c << "    action.id = \"" << cpp_escape(action.id) << "\";\n";
        c << "    action.name = \"" << cpp_escape(action.name) << "\";\n";
        c << "    action.args = {";
        for (std::size_t i = 0; i < action.args.size(); ++i) {
            if (i) c << ", ";
            c << "\"" << cpp_escape(action.args[i]) << "\"";
        }
        c << "};\n";
        c << "    identity.desktop.actions.push_back(action);\n  }\n";
    }
    c << "  identity.desktop.startup_notify = "
      << (identity.desktop.startup_notify ? "true" : "false") << ";\n";
    c << "  identity.desktop.terminal = "
      << (identity.desktop.terminal ? "true" : "false") << ";\n";
    c << "  identity.desktop.version = \"" << cpp_escape(identity.desktop.version)
      << "\";\n";
    c << "  identity.desktop.license = \"" << cpp_escape(identity.desktop.license)
      << "\";\n";
    c << "  identity.desktop.homepage = \"" << cpp_escape(identity.desktop.homepage)
      << "\";\n";
    c << "  identity.desktop.developer_name = \""
      << cpp_escape(identity.desktop.developer_name) << "\";\n";
    c << "  identity.icon.name = \"" << cpp_escape(icon_name) << "\";\n";
    c << "  identity.icon.svg = \"" << cpp_escape(identity.icon.svg) << "\";\n";
    c << "  identity.icon.symbolic_svg = \"" << cpp_escape(identity.icon.symbolic_svg)
      << "\";\n";
    c << "  identity.icon.bitmaps.clear();\n";
    for (std::size_t i = 0; i < identity.icon.bitmaps.size(); ++i) {
        c << "  {\n    IconBitmap bitmap;\n";
        c << "    if (decode_png_bitmap(kIconPng" << i << ", sizeof(kIconPng" << i
          << "), bitmap)) {\n";
        c << "      identity.icon.bitmaps.push_back(std::move(bitmap));\n    }\n  }\n";
    }
    c << "  return identity;\n}\n\n";
    c << "struct GeneratedIdentityRegistry {\n";
    c << "  GeneratedIdentityRegistry() {\n";
    c << "    static const AppIdentity identity = build_generated_identity();\n";
    c << "    set_embedded_app_identity(&identity);\n";
    c << "  }\n";
    c << "};\n";
    c << "const GeneratedIdentityRegistry kGeneratedIdentityRegistry;\n\n";
    c << "} // namespace\n} // namespace bamboo::desktop\n";
    if (!write_file(cpp_path, c.str(), err)) return false;
    return true;
}

bool load_manifest_and_icon(const std::string& manifest_path, const std::string& exec_override,
                            AppManifest& manifest, std::string& err) {
    if (!load_app_manifest(manifest_path, manifest, &err)) return false;
    if (!exec_override.empty()) manifest.identity.desktop.exec = exec_override;
    if (!load_manifest_icon(manifest, manifest.identity, &err)) return false;
    return true;
}

bool generate_artifacts(const AppManifest& manifest, const std::string& staging_dir,
                        const std::string& generated_cpp, const std::string& generated_header,
                        std::string& err) {
    const AppIdentity& identity = manifest.identity;
    const fs::path staging(staging_dir);
    std::error_code ec;
    for (const char* sub : {"share", "packaging", "win32"}) {
        fs::remove_all(staging / sub, ec);
    }
    const std::string icon_name = resolved_icon_name(identity);

    // Freedesktop desktop entry + AppStream metainfo.
    if (!write_file(staging / "share" / "applications" / desktop_file_name(identity.app_id),
                    render_desktop_entry(identity, false), err)) {
        return false;
    }
    if (!write_file(staging / "share" / "metainfo" / metainfo_file_name(identity.app_id),
                    render_metainfo_xml(identity, false), err)) {
        return false;
    }

    std::vector<IcoEntry> ico_entries;
    std::vector<IcnsEntry> icns_entries;
    std::vector<std::pair<IconBitmap, std::vector<std::uint8_t>>> pngs;
    pngs.reserve(identity.icon.bitmaps.size());
    for (const auto& bitmap : identity.icon.bitmaps) {
        std::vector<std::uint8_t> png;
        if (!encode_png_bitmap(bitmap, png, &err)) return false;
        pngs.emplace_back(bitmap, png);
        const fs::path png_path = staging / "share" / "icons" / "hicolor" /
                                  (std::to_string(bitmap.width) + "x" +
                                   std::to_string(bitmap.height)) /
                                  "apps" / (icon_name + ".png");
        if (!write_file(png_path, png, err)) return false;
        if (bitmap.width <= defaults::ico_max_size && bitmap.height <= defaults::ico_max_size) {
            IcoEntry entry;
            entry.width = bitmap.width;
            entry.height = bitmap.height;
            entry.png = png;
            ico_entries.push_back(std::move(entry));
        }
        if (const char* type = icns_type_for_size(bitmap.width)) {
            IcnsEntry entry;
            std::memcpy(entry.type, type, 4);
            entry.png = png;
            icns_entries.push_back(std::move(entry));
        }
    }
    if (!identity.icon.svg.empty()) {
        if (!write_file(staging / "share" / "icons" / "hicolor" / "scalable" / "apps" /
                            (icon_name + ".svg"),
                        identity.icon.svg, err)) {
            return false;
        }
    }
    if (!identity.icon.symbolic_svg.empty()) {
        if (!write_file(staging / "share" / "icons" / "hicolor" / "symbolic" / "apps" /
                            (icon_name + "-symbolic.svg"),
                        identity.icon.symbolic_svg, err)) {
            return false;
        }
    }

    // Fallback master bitmap for platform containers when the manifest sizes
    // do not include the standard platform sizes.
    IconBitmap master;
    bool master_loaded = false;
    bool master_failed = false;
    auto ensure_master = [&]() -> bool {
        if (master_loaded) return true;
        if (master_failed) return false;
        std::string master_error;
        if (!load_png_bitmap_file(manifest.master_icon_path, master, &master_error)) {
            master_failed = true;
            err = "icon.master: " + master_error;
            return false;
        }
        master_loaded = true;
        return true;
    };

    if (ico_entries.empty()) {
        if (!ensure_master()) return false;
        const int size = std::min(defaults::ico_max_size, master.width);
        IconBitmap bitmap = size == master.width ? master : resize_icon_bitmap(master, size, &err);
        if (!bitmap.valid()) {
            if (err.empty()) err = "failed to resize icon for ICO";
            return false;
        }
        std::vector<std::uint8_t> png;
        if (!encode_png_bitmap(bitmap, png, &err)) return false;
        IcoEntry entry;
        entry.width = size;
        entry.height = size;
        entry.png = std::move(png);
        ico_entries.push_back(std::move(entry));
    }
    const std::vector<std::uint8_t> ico = build_ico(ico_entries, &err);
    if (ico.empty()) return false;
    if (!write_file(staging / "icon.ico", ico, err)) return false;
    if (!write_file(staging / "win32" / "icon.ico", ico, err)) return false;
    if (!write_file(staging / "win32" / "app.rc",
                    render_win32_rc(identity, "icon.ico"), err)) {
        return false;
    }

    if (icns_entries.empty()) {
        if (!ensure_master()) return false;
        for (int size : kIcnsFallbackSizes) {
            if (size > master.width) continue;
            const char* type = icns_type_for_size(size);
            if (!type) continue;
            IconBitmap bitmap = size == master.width ? master
                                                     : resize_icon_bitmap(master, size, &err);
            if (!bitmap.valid()) {
                if (err.empty()) err = "failed to resize icon for ICNS";
                return false;
            }
            std::vector<std::uint8_t> png;
            if (!encode_png_bitmap(bitmap, png, &err)) return false;
            IcnsEntry entry;
            std::memcpy(entry.type, type, 4);
            entry.png = std::move(png);
            icns_entries.push_back(std::move(entry));
        }
    }
    const std::vector<std::uint8_t> icns = build_icns(icns_entries, &err);
    if (icns.empty()) return false;
    if (!write_file(staging / "icon.icns", icns, err)) return false;

    if (!write_file(staging / "Info.plist", render_info_plist(identity), err)) return false;

    // Packaging recipes reusing the generated artifacts.
    if (!write_file(staging / "packaging" / "flatpak" / (identity.app_id + ".yml"),
                    render_flatpak_manifest(identity), err)) {
        return false;
    }
    if (!write_file(staging / "packaging" / "snap" / "snapcraft.yaml",
                    render_snapcraft_yaml(identity), err)) {
        return false;
    }
    if (!write_file(staging / "packaging" / "snap" / "gui" / desktop_file_name(identity.app_id),
                    render_desktop_entry(identity, false), err)) {
        return false;
    }
    if (!pngs.empty()) {
        const auto& largest = pngs.back();
        if (!write_file(staging / "packaging" / "snap" / "gui" / (icon_name + ".png"),
                        largest.second, err)) {
            return false;
        }
    }

    if (!write_generated_sources(identity, generated_cpp, generated_header, err)) {
        return false;
    }
    return true;
}

void set_env_var(const char* name, const std::string& value) {
#if defined(_WIN32)
    _putenv_s(name, value.c_str());
#else
    setenv(name, value.c_str(), 1);
#endif
}

struct Cli {
    std::string command;
    std::string manifest;
    std::string staging;
    std::string generated_cpp;
    std::string generated_header;
    std::string exec_override;
    std::string xdg_data_home;
    std::string app_id;
    bool force = false;
    bool no_cache = false;
};

bool parse_cli(int argc, char** argv, Cli& cli, std::string& err) {
    if (argc < 2) {
        err = "missing command";
        return false;
    }
    cli.command = argv[1];
    if (cli.command == "--help" || cli.command == "-h" || cli.command == "help") {
        cli.command = "help";
        return true;
    }
    for (int i = 2; i < argc; ++i) {
        const std::string arg = argv[i];
        auto need_value = [&](std::string& out) -> bool {
            if (i + 1 >= argc) {
                err = "option " + arg + " requires a value";
                return false;
            }
            out = argv[++i];
            return true;
        };
        if (arg == "--manifest") {
            if (!need_value(cli.manifest)) return false;
        } else if (arg == "--staging") {
            if (!need_value(cli.staging)) return false;
        } else if (arg == "--generated-cpp") {
            if (!need_value(cli.generated_cpp)) return false;
        } else if (arg == "--generated-header") {
            if (!need_value(cli.generated_header)) return false;
        } else if (arg == "--exec") {
            if (!need_value(cli.exec_override)) return false;
        } else if (arg == "--xdg-data-home") {
            if (!need_value(cli.xdg_data_home)) return false;
        } else if (arg == "--app-id") {
            if (!need_value(cli.app_id)) return false;
        } else if (arg == "--force") {
            cli.force = true;
        } else if (arg == "--no-cache") {
            cli.no_cache = true;
        } else {
            err = "unknown option: " + arg;
            return false;
        }
    }
    return true;
}

} // namespace

int main(int argc, char** argv) {
    Cli cli;
    std::string err;
    if (!parse_cli(argc, argv, cli, err)) {
        std::cerr << "bamboo_iconpack: " << err << "\n";
        print_usage();
        return 2;
    }
    if (cli.command == "help") {
        print_usage();
        return 0;
    }
    if (cli.command == "validate") {
        if (cli.manifest.empty()) {
            std::cerr << "bamboo_iconpack: validate requires --manifest\n";
            return 2;
        }
        AppManifest manifest;
        if (!load_manifest_and_icon(cli.manifest, cli.exec_override, manifest, err)) {
            std::cerr << "bamboo_iconpack: " << cli.manifest << ": " << err << "\n";
            return 1;
        }
        std::cout << "valid: " << manifest.identity.app_id << " ("
                  << manifest.identity.icon.bitmaps.size() << " icon sizes)\n";
        return 0;
    }
    if (cli.command == "generate") {
        if (cli.manifest.empty() || cli.staging.empty()) {
            std::cerr << "bamboo_iconpack: generate requires --manifest and --staging\n";
            return 2;
        }
        AppManifest manifest;
        if (!load_manifest_and_icon(cli.manifest, cli.exec_override, manifest, err)) {
            std::cerr << "bamboo_iconpack: " << cli.manifest << ": " << err << "\n";
            return 1;
        }
        if (!generate_artifacts(manifest, cli.staging, cli.generated_cpp,
                                cli.generated_header, err)) {
            std::cerr << "bamboo_iconpack: generate failed: " << err << "\n";
            return 1;
        }
        return 0;
    }
    if (cli.command == "install-user") {
        if (cli.manifest.empty()) {
            std::cerr << "bamboo_iconpack: install-user requires --manifest\n";
            return 2;
        }
        AppManifest manifest;
        if (!load_manifest_and_icon(cli.manifest, cli.exec_override, manifest, err)) {
            std::cerr << "bamboo_iconpack: " << cli.manifest << ": " << err << "\n";
            return 1;
        }
        if (!cli.xdg_data_home.empty()) set_env_var("XDG_DATA_HOME", cli.xdg_data_home);
        DesktopInstallOptions options;
        options.force = cli.force;
        options.refresh_caches = !cli.no_cache;
        const DesktopInstallResult result =
            install_desktop_integration(manifest.identity, options);
        if (!result.ok) {
            std::cerr << "bamboo_iconpack: " << result.message << "\n";
            return 1;
        }
        std::cout << result.message << "\n";
        for (const auto& file : result.files) std::cout << "  " << file << "\n";
        return 0;
    }
    if (cli.command == "remove-user") {
        if (cli.app_id.empty()) {
            std::cerr << "bamboo_iconpack: remove-user requires --app-id\n";
            return 2;
        }
        if (!cli.xdg_data_home.empty()) set_env_var("XDG_DATA_HOME", cli.xdg_data_home);
        DesktopInstallOptions options;
        options.force = cli.force;
        options.refresh_caches = !cli.no_cache;
        const DesktopInstallResult result = remove_desktop_integration(cli.app_id, options);
        if (!result.ok) {
            std::cerr << "bamboo_iconpack: " << result.message << "\n";
            return 1;
        }
        std::cout << result.message << "\n";
        for (const auto& file : result.files) std::cout << "  " << file << "\n";
        return 0;
    }
    std::cerr << "bamboo_iconpack: unknown command \"" << cli.command << "\"\n";
    print_usage();
    return 2;
}
