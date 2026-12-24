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

#include <bamboo/platform/desktop/AppManifest.hpp>
#include <bamboo/platform/desktop/IconImage.hpp>

#include <bamboo/json/json.hpp>

#include <algorithm>
#include <cctype>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <set>
#include <sstream>

namespace bamboo::desktop {
namespace {

using Json = json::Value;

bool has_control_chars(std::string_view s, bool allow_tab = false) {
    for (unsigned char c : s) {
        if (c == '\n' || c == '\r' || c == '\0') return true;
        if (c < 0x20 && !(allow_tab && c == '\t')) return true;
        if (c == 0x7f) return true;
    }
    return false;
}

bool is_relative_safe_path(std::string_view path) {
    if (path.empty()) return false;
    if (path[0] == '/' || path[0] == '\\') return false;
    // Windows drive letter / UNC paths.
    if (path.size() >= 2 && path[1] == ':') return false;
    std::filesystem::path p(path);
    if (p.is_absolute()) return false;
    for (const auto& part : p) {
        if (part == "..") return false;
    }
    return true;
}

std::string join_path(const std::string& base, std::string_view rel) {
    if (rel.empty()) return {};
    if (base.empty()) return std::string(rel);
    return (std::filesystem::path(base) / std::filesystem::path(rel)).string();
}

bool read_text_file(const std::string& path, std::string& out, std::string* error) {
    std::ifstream file(path, std::ios::binary);
    if (!file) {
        if (error) *error = "cannot read file: " + path;
        return false;
    }
    std::ostringstream ss;
    ss << file.rdbuf();
    out = ss.str();
    return true;
}

const Json* require_object(const Json& root, std::string_view key,
                           const Json*& out, std::string& err) {
    const Json* v = root.get(key);
    if (!v) {
        err = "missing required field \"" + std::string(key) + "\"";
        return nullptr;
    }
    if (v->kind != Json::Kind::Object) {
        err = "field \"" + std::string(key) + "\" must be an object";
        return nullptr;
    }
    out = v;
    return v;
}

bool require_string_field(const Json& obj, std::string_view key, std::string& out,
                          bool allow_newline, std::string& err) {
    const Json* v = obj.get(key);
    if (!v) {
        err = "missing required field \"" + std::string(key) + "\"";
        return false;
    }
    if (v->kind != Json::Kind::String) {
        err = "field \"" + std::string(key) + "\" must be a string";
        return false;
    }
    if (v->string.empty()) {
        err = "field \"" + std::string(key) + "\" must not be empty";
        return false;
    }
    if (!allow_newline && has_control_chars(v->string, false)) {
        err = "field \"" + std::string(key) + "\" contains control characters";
        return false;
    }
    out = v->string;
    return true;
}

bool optional_string_field(const Json& obj, std::string_view key, std::string& out,
                           std::string& err) {
    const Json* v = obj.get(key);
    if (!v) return true;
    if (v->kind != Json::Kind::String) {
        err = "field \"" + std::string(key) + "\" must be a string";
        return false;
    }
    if (has_control_chars(v->string, false)) {
        err = "field \"" + std::string(key) + "\" contains control characters";
        return false;
    }
    out = v->string;
    return true;
}

bool optional_bool_field(const Json& obj, std::string_view key, bool& out,
                         std::string& err) {
    const Json* v = obj.get(key);
    if (!v) return true;
    if (v->kind != Json::Kind::Bool) {
        err = "field \"" + std::string(key) + "\" must be a boolean";
        return false;
    }
    out = v->boolean;
    return true;
}

bool string_array_field(const Json& obj, std::string_view key,
                        std::vector<std::string>& out, bool allow_empty,
                        std::string& err) {
    const Json* v = obj.get(key);
    if (!v) return true;
    if (v->kind != Json::Kind::Array) {
        err = "field \"" + std::string(key) + "\" must be an array of strings";
        return false;
    }
    out.clear();
    if (!allow_empty && v->array.empty()) {
        err = "field \"" + std::string(key) + "\" must not be empty";
        return false;
    }
    for (std::size_t i = 0; i < v->array.size(); ++i) {
        const Json& item = v->array[i];
        if (item.kind != Json::Kind::String || item.string.empty()) {
            err = "field \"" + std::string(key) + "\"[" + std::to_string(i) +
                  "] must be a non-empty string";
            return false;
        }
        if (has_control_chars(item.string, false)) {
            err = "field \"" + std::string(key) + "\"[" + std::to_string(i) +
                  "] contains control characters";
            return false;
        }
        out.push_back(item.string);
    }
    return true;
}

bool valid_mime_type(std::string_view mime) {
    const std::size_t slash = mime.find('/');
    if (slash == std::string_view::npos || slash == 0 || slash + 1 >= mime.size()) {
        return false;
    }
    auto valid_part = [](std::string_view part) {
        if (part.empty()) return false;
        for (char c : part) {
            const unsigned char uc = static_cast<unsigned char>(c);
            if (!(std::isalnum(uc) || c == '.' || c == '+' || c == '-' || c == '_')) {
                return false;
            }
        }
        return true;
    };
    return valid_part(mime.substr(0, slash)) && valid_part(mime.substr(slash + 1));
}

bool valid_desktop_word(std::string_view s) {
    if (s.empty()) return false;
    for (char c : s) {
        const unsigned char uc = static_cast<unsigned char>(c);
        if (!(std::isalnum(uc) || c == '-')) return false;
    }
    return true;
}

bool valid_wm_class(std::string_view s) {
    if (s.empty() || s.size() > 255) return false;
    for (char c : s) {
        const unsigned char uc = static_cast<unsigned char>(c);
        if (!(std::isalnum(uc) || c == '_' || c == '-' || c == '.')) return false;
    }
    return true;
}

bool valid_version(std::string_view s) {
    if (s.empty()) return false;
    for (char c : s) {
        const unsigned char uc = static_cast<unsigned char>(c);
        if (!(std::isalnum(uc) || c == '.' || c == '+' || c == '-' || c == '_' || c == '~')) {
            return false;
        }
    }
    return true;
}

bool validate_known_keys(const Json& obj, std::initializer_list<std::string_view> known,
                         std::string_view context, std::string& err) {
    for (const auto& [key, value] : obj.object) {
        (void)value;
        bool found = false;
        for (std::string_view k : known) {
            if (key == k) {
                found = true;
                break;
            }
        }
        if (!found) {
            err = "unknown field \"" + key + "\" in " +
                  (context.empty() ? std::string("manifest") : std::string(context));
            return false;
        }
    }
    return true;
}

bool is_power_of_two(int v) {
    return v > 0 && (v & (v - 1)) == 0;
}

} // namespace

bool parse_app_manifest(std::string_view json_text, const std::string& manifest_dir,
                        AppManifest& out, std::string* error) {
    out = AppManifest{};
    out.base_dir = manifest_dir;
    std::string json_error;
    auto parsed = json::parse(json_text, &json_error);
    if (!parsed) {
        if (error) *error = "invalid JSON: " + json_error;
        return false;
    }
    const Json& root = *parsed;
    if (root.kind != Json::Kind::Object) {
        if (error) *error = "manifest must be a JSON object";
        return false;
    }

    std::string err;
    if (!validate_known_keys(root,
                             {"$schema", "id", "name", "comment", "generic_name",
                              "categories", "mime_types", "keywords", "exec",
                              "exec_args", "actions", "startup_notify", "terminal",
                              "version", "license", "homepage", "developer_name",
                              "wm_class", "icon", "install_user_desktop"},
                             "", err)) {
        if (error) *error = err;
        return false;
    }

    AppIdentity& identity = out.identity;
    DesktopOptions& desktop = identity.desktop;

    if (!require_string_field(root, "id", identity.app_id, false, err)) {
        if (error) *error = err;
        return false;
    }
    std::string reason;
    if (!valid_app_id(identity.app_id, &reason)) {
        if (error) *error = "invalid field \"id\": " + reason;
        return false;
    }
    if (!require_string_field(root, "name", desktop.name, false, err) ||
        !require_string_field(root, "comment", desktop.comment, false, err)) {
        if (error) *error = err;
        return false;
    }

    if (!optional_string_field(root, "generic_name", desktop.generic_name, err) ||
        !optional_string_field(root, "exec", desktop.exec, err) ||
        !optional_string_field(root, "version", desktop.version, err) ||
        !optional_string_field(root, "license", desktop.license, err) ||
        !optional_string_field(root, "homepage", desktop.homepage, err) ||
        !optional_string_field(root, "developer_name", desktop.developer_name, err) ||
        !optional_string_field(root, "wm_class", identity.wm_class, err)) {
        if (error) *error = err;
        return false;
    }
    if (desktop.version.empty()) desktop.version = defaults::version;
    if (!valid_version(desktop.version)) {
        if (error) *error = "field \"version\" contains invalid characters";
        return false;
    }
    if (!desktop.homepage.empty() &&
        !(desktop.homepage.starts_with("https://") ||
          desktop.homepage.starts_with("http://"))) {
        if (error) *error = "field \"homepage\" must start with http:// or https://";
        return false;
    }
    if (desktop.exec.empty()) desktop.exec = desktop.name;
    if (has_control_chars(desktop.exec, false)) {
        if (error) *error = "field \"exec\" contains control characters";
        return false;
    }
    if (!identity.wm_class.empty() && !valid_wm_class(identity.wm_class)) {
        if (error) *error =
            "field \"wm_class\" may only contain [A-Za-z0-9_.-] and must not be empty";
        return false;
    }
    if (identity.wm_class.empty()) identity.wm_class = derive_wm_class(identity.app_id);
    if (!valid_wm_class(identity.wm_class)) {
        if (error) *error = "derived wm_class \"" + identity.wm_class + "\" is invalid";
        return false;
    }

    if (!optional_bool_field(root, "startup_notify", desktop.startup_notify, err) ||
        !optional_bool_field(root, "terminal", desktop.terminal, err) ||
        !optional_bool_field(root, "install_user_desktop", identity.install_user_desktop, err)) {
        if (error) *error = err;
        return false;
    }

    if (!string_array_field(root, "categories", desktop.categories, true, err) ||
        !string_array_field(root, "mime_types", desktop.mime_types, true, err) ||
        !string_array_field(root, "keywords", desktop.keywords, true, err) ||
        !string_array_field(root, "exec_args", desktop.exec_args, true, err)) {
        if (error) *error = err;
        return false;
    }
    for (const auto& category : desktop.categories) {
        if (!valid_desktop_word(category)) {
            if (error) *error = "invalid category \"" + category +
                                "\" (expected [A-Za-z0-9-]+)";
            return false;
        }
    }
    {
        std::set<std::string> seen;
        for (const auto& mime : desktop.mime_types) {
            if (!valid_mime_type(mime)) {
                if (error) *error = "invalid mime type \"" + mime +
                                    "\" (expected type/subtype)";
                return false;
            }
            if (!seen.insert(mime).second) {
                if (error) *error = "duplicate mime type \"" + mime + "\"";
                return false;
            }
        }
    }
    {
        std::set<std::string> seen;
        for (const auto& kw : desktop.keywords) {
            if (kw.find(';') != std::string::npos) {
                if (error) *error = "keyword \"" + kw + "\" must not contain ';'";
                return false;
            }
            if (!seen.insert(kw).second) {
                if (error) *error = "duplicate keyword \"" + kw + "\"";
                return false;
            }
        }
    }

    // Actions.
    if (const Json* actions = root.get("actions")) {
        if (actions->kind != Json::Kind::Array) {
            if (error) *error = "field \"actions\" must be an array";
            return false;
        }
        std::set<std::string> seen_ids;
        for (std::size_t i = 0; i < actions->array.size(); ++i) {
            const Json& item = actions->array[i];
            const std::string ctx = "actions[" + std::to_string(i) + "]";
            if (item.kind != Json::Kind::Object) {
                if (error) *error = ctx + " must be an object";
                return false;
            }
            if (!validate_known_keys(item, {"id", "name", "args"}, ctx, err)) {
                if (error) *error = err;
                return false;
            }
            DesktopAction action;
            const Json* id = item.get("id");
            const Json* name = item.get("name");
            if (!id || id->kind != Json::Kind::String || id->string.empty()) {
                if (error) *error = ctx + " missing string \"id\"";
                return false;
            }
            if (!valid_desktop_word(id->string)) {
                if (error) *error = ctx + " has invalid id \"" + id->string +
                                    "\" (expected [A-Za-z0-9-]+)";
                return false;
            }
            if (!seen_ids.insert(id->string).second) {
                if (error) *error = "duplicate action id \"" + id->string + "\"";
                return false;
            }
            if (!name || name->kind != Json::Kind::String || name->string.empty() ||
                has_control_chars(name->string, false)) {
                if (error) *error = ctx + " missing non-empty string \"name\"";
                return false;
            }
            action.id = id->string;
            action.name = name->string;
            if (!string_array_field(item, "args", action.args, true, err)) {
                if (error) *error = ctx + ": " + err;
                return false;
            }
            desktop.actions.push_back(std::move(action));
        }
    }

    // Icon block.
    const Json* icon = nullptr;
    if (!require_object(root, "icon", icon, err)) {
        if (error) *error = err;
        return false;
    }
    if (!validate_known_keys(*icon, {"master", "svg", "symbolic", "sizes", "name"},
                             "icon", err)) {
        if (error) *error = err;
        return false;
    }
    std::string master_rel;
    if (!require_string_field(*icon, "master", master_rel, false, err)) {
        if (error) *error = "icon: " + err;
        return false;
    }
    if (!is_relative_safe_path(master_rel)) {
        if (error) *error = "icon.master must be a relative path without '..': " + master_rel;
        return false;
    }
    if (master_rel.size() < 4 ||
        !(master_rel.ends_with(".png") || master_rel.ends_with(".PNG"))) {
        if (error) *error = "icon.master must be a .png file: " + master_rel;
        return false;
    }
    out.master_icon_path = join_path(manifest_dir, master_rel);

    std::string svg_rel, symbolic_rel, icon_override;
    if (!optional_string_field(*icon, "svg", svg_rel, err) ||
        !optional_string_field(*icon, "symbolic", symbolic_rel, err) ||
        !optional_string_field(*icon, "name", icon_override, err)) {
        if (error) *error = "icon: " + err;
        return false;
    }
    auto check_svg = [&](const std::string& rel, const char* field) -> bool {
        if (rel.empty()) return true;
        if (!is_relative_safe_path(rel)) {
            if (error) *error = std::string("icon.") + field +
                                " must be a relative path without '..': " + rel;
            return false;
        }
        if (rel.size() < 4 || !(rel.ends_with(".svg") || rel.ends_with(".SVG"))) {
            if (error) *error = std::string("icon.") + field +
                                " must be a .svg file: " + rel;
            return false;
        }
        return true;
    };
    if (!check_svg(svg_rel, "svg") || !check_svg(symbolic_rel, "symbolic")) return false;
    out.svg_icon_path = join_path(manifest_dir, svg_rel);
    out.symbolic_icon_path = join_path(manifest_dir, symbolic_rel);
    identity.icon.name = icon_override.empty() ? identity.app_id : icon_override;
    if (!valid_icon_name(identity.icon.name, &reason)) {
        if (error) *error = "icon.name: " + reason;
        return false;
    }
    identity.icon.svg_path = !out.svg_icon_path.empty() ? out.svg_icon_path
                                                        : out.symbolic_icon_path;

    out.icon_sizes.clear();
    if (const Json* sizes = icon->get("sizes")) {
        if (sizes->kind != Json::Kind::Array || sizes->array.empty()) {
            if (error) *error = "icon.sizes must be a non-empty array of integers";
            return false;
        }
        std::set<int> seen_sizes;
        for (std::size_t i = 0; i < sizes->array.size(); ++i) {
            const Json& v = sizes->array[i];
            if (v.kind != Json::Kind::Number || !std::isfinite(v.number) ||
                std::floor(v.number) != v.number) {
                if (error) *error = "icon.sizes[" + std::to_string(i) +
                                    "] must be an integer";
                return false;
            }
            const long long n = static_cast<long long>(v.number);
            if (n < defaults::icon_size_min || n > defaults::icon_size_max) {
                if (error) *error = "icon.sizes[" + std::to_string(i) +
                                    "] is out of range [" +
                                    std::to_string(defaults::icon_size_min) + ", " +
                                    std::to_string(defaults::icon_size_max) + "]";
                return false;
            }
            if (!seen_sizes.insert(static_cast<int>(n)).second) {
                if (error) *error = "icon.sizes contains duplicate size " +
                                    std::to_string(n);
                return false;
            }
            out.icon_sizes.push_back(static_cast<int>(n));
        }
        std::sort(out.icon_sizes.begin(), out.icon_sizes.end());
    } else {
        out.icon_sizes.assign(defaults::icon_sizes.begin(), defaults::icon_sizes.end());
    }

    // `$schema` is metadata; validate type if present.
    if (const Json* schema = root.get("$schema")) {
        if (schema->kind != Json::Kind::String) {
            if (error) *error = "field \"$schema\" must be a string";
            return false;
        }
    }

    return true;
}

bool load_app_manifest(const std::string& path, AppManifest& out, std::string* error) {
    std::string text;
    if (!read_text_file(path, text, error)) return false;
    const std::filesystem::path p(path);
    const std::string dir = p.has_parent_path() ? p.parent_path().string() : std::string(".");
    if (!parse_app_manifest(text, dir, out, error)) return false;
    out.source_path = path;
    std::error_code ec;
    if (!std::filesystem::is_regular_file(out.master_icon_path, ec)) {
        if (error) *error = "icon.master not found: " + out.master_icon_path;
        return false;
    }
    if (!out.svg_icon_path.empty() && !std::filesystem::is_regular_file(out.svg_icon_path, ec)) {
        if (error) *error = "icon.svg not found: " + out.svg_icon_path;
        return false;
    }
    if (!out.symbolic_icon_path.empty() &&
        !std::filesystem::is_regular_file(out.symbolic_icon_path, ec)) {
        if (error) *error = "icon.symbolic not found: " + out.symbolic_icon_path;
        return false;
    }
    return true;
}

bool load_manifest_icon(const AppManifest& manifest, AppIdentity& identity,
                        std::string* error) {
    IconBitmap master;
    if (!load_png_bitmap_file(manifest.master_icon_path, master, error)) return false;
    if (master.width != master.height) {
        if (error) *error = "icon.master must be square (got " +
                            std::to_string(master.width) + "x" +
                            std::to_string(master.height) + ")";
        return false;
    }
    if (master.width < defaults::master_icon_min ||
        master.width > defaults::master_icon_max ||
        !is_power_of_two(master.width)) {
        if (error) *error = "icon.master side must be a power of two between " +
                            std::to_string(defaults::master_icon_min) + " and " +
                            std::to_string(defaults::master_icon_max) +
                            " (got " + std::to_string(master.width) + ")";
        return false;
    }
    if (manifest.icon_sizes.empty()) {
        if (error) *error = "manifest has no icon.sizes";
        return false;
    }
    const AppIdentity base = manifest.identity;
    identity = base;
    identity.icon.bitmaps.clear();
    for (int size : manifest.icon_sizes) {
        if (size > master.width) {
            if (error) *error = "icon.sizes contains " + std::to_string(size) +
                                " larger than the master icon (" +
                                std::to_string(master.width) + ")";
            return false;
        }
        IconBitmap bitmap;
        if (size == master.width) {
            bitmap = master;
        } else {
            bitmap = resize_icon_bitmap(master, size, error);
            if (!bitmap.valid()) {
                if (error && error->empty()) *error = "failed to resize icon";
                return false;
            }
        }
        identity.icon.bitmaps.push_back(std::move(bitmap));
    }
    auto read_text = [&](const std::string& path, std::string& out_text) -> bool {
        std::string read_error;
        if (!read_text_file(path, out_text, &read_error)) {
            if (error) *error = read_error;
            return false;
        }
        return true;
    };
    identity.icon.svg.clear();
    identity.icon.symbolic_svg.clear();
    auto looks_like_svg = [&](const std::string& content, const char* field) -> bool {
        if (content.find("<svg") == std::string::npos) {
            if (error) *error = std::string("icon.") + field +
                                " is not an SVG document (missing <svg>)";
            return false;
        }
        return true;
    };
    if (!manifest.svg_icon_path.empty()) {
        if (!read_text(manifest.svg_icon_path, identity.icon.svg)) return false;
        if (!looks_like_svg(identity.icon.svg, "svg")) return false;
        identity.icon.svg_path = manifest.svg_icon_path;
    }
    if (!manifest.symbolic_icon_path.empty()) {
        if (!read_text(manifest.symbolic_icon_path, identity.icon.symbolic_svg)) return false;
        if (!looks_like_svg(identity.icon.symbolic_svg, "symbolic")) return false;
        if (identity.icon.svg.empty()) {
            identity.icon.svg = identity.icon.symbolic_svg;
            identity.icon.svg_path = manifest.symbolic_icon_path;
        }
    }
    return true;
}

} // namespace bamboo::desktop
