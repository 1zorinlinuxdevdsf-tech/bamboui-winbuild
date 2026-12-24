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

#include <bamboo/components/icon/IconPack.hpp>

#include <bamboo/core/log.hpp>

#if defined(_WIN32)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#endif
#include <algorithm>
#include <cctype>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

namespace bamboo::icons {

namespace {

namespace fs = std::filesystem;

constexpr std::size_t kMaxSvgBytes = 1024 * 1024;

std::string normalize(std::string_view name) {
    while (!name.empty() && (name.front() == ' ' || name.front() == '\t')) {
        name.remove_prefix(1);
    }
    while (!name.empty() && (name.back() == ' ' || name.back() == '\t')) {
        name.remove_suffix(1);
    }

    std::string out;
    out.reserve(name.size());
    for (const char c : name) {
        if (c == '_') {
            out.push_back('-');
        } else {
            out.push_back(char(std::tolower(static_cast<unsigned char>(c))));
        }
    }
    return out;
}

std::string read_file(const fs::path& path);

// Generated package headers store their asset paths relative to the build
// root, so a window launched from anywhere else (a build directory, a desktop
// launcher, an IDE) would miss every icon and fall back to the placeholder.
// A relative path is therefore retried next to the executable and up its
// parent chain before giving up.
std::string read_asset(std::string_view path) {
    std::string source = read_file(fs::path(path));
    if (!source.empty()) return source;

    const fs::path candidate(path);
    if (candidate.is_absolute()) return source;

#if defined(_WIN32)
    char exe_buf[MAX_PATH];
    const DWORD exe_len = GetModuleFileNameA(nullptr, exe_buf, MAX_PATH);
    if (exe_len == 0) return source;
    fs::path dir = fs::path(std::string(exe_buf, exe_len)).parent_path();
    for (int up = 0; up < 4 && !dir.empty(); ++up) {
        source = read_file(dir / candidate);
        if (!source.empty()) return source;
        dir = dir.parent_path();
    }
#elif defined(__unix__) || defined(__APPLE__)
    std::error_code ec;
    const fs::path self = fs::read_symlink("/proc/self/exe", ec);
    if (ec) return source;

    fs::path dir = self.parent_path();
    for (int up = 0; up < 4 && !dir.empty(); ++up) {
        source = read_file(dir / candidate);
        if (!source.empty()) return source;
        dir = dir.parent_path();
    }
#endif
    return source;
}

std::string read_file(const fs::path& path) {
    std::error_code ec;
    const auto size = fs::file_size(path, ec);
    if (ec || size == 0 || size > kMaxSvgBytes) return {};

    std::ifstream in(path, std::ios::binary);
    if (!in) return {};
    std::string out(static_cast<std::size_t>(size), '\0');
    in.read(out.data(), static_cast<std::streamsize>(out.size()));
    if (!in && !in.eof()) return {};
    return out;
}

int base64_value(char c) {
    if (c >= 'A' && c <= 'Z') return c - 'A';
    if (c >= 'a' && c <= 'z') return c - 'a' + 26;
    if (c >= '0' && c <= '9') return c - '0' + 52;
    if (c == '+') return 62;
    if (c == '/') return 63;
    return -1;
}

std::string base64_decode(std::string_view text) {
    std::string out;
    out.reserve(text.size() * 3 / 4);
    uint32_t bits = 0;
    int count = 0;
    for (char c : text) {
        if (c == '=') break;
        const int value = base64_value(c);
        if (value < 0) continue;
        bits = (bits << 6) | uint32_t(value);
        count += 6;
        if (count >= 8) {
            count -= 8;
            out.push_back(char((bits >> count) & 0xFF));
        }
    }
    return out;
}

// React/Vue icon packages keep the original SVG in a preview comment:
//   data:image/svg+xml;base64,PHN2Zy...
// Extracting it lets the runtime consume real npm packages, not only folders
// that already contain .svg files.
std::string svg_from_js(std::string_view source) {
    constexpr std::string_view marker = "data:image/svg+xml;base64,";
    const auto at = source.find(marker);
    if (at == std::string_view::npos) return {};

    const auto begin = at + marker.size();
    const auto end = source.find_first_not_of(
        "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/=", begin);
    const std::string svg = base64_decode(source.substr(begin, end - begin));
    return svg.find("<svg") != std::string::npos ? svg : std::string{};
}

std::string kebab_case(std::string_view text) {
    std::string out;
    out.reserve(text.size());
    for (char c : text) {
        const unsigned char u = static_cast<unsigned char>(c);
        if (std::isalnum(u)) {
            if (std::isupper(u) && !out.empty() && out.back() != '-' &&
                (std::islower(static_cast<unsigned char>(out.back())) ||
                 std::isdigit(static_cast<unsigned char>(out.back())))) {
                out.push_back('-');
            }
            out.push_back(char(std::tolower(u)));
        } else if (!out.empty() && out.back() != '-') {
            out.push_back('-');
        }
    }
    while (!out.empty() && out.back() == '-') out.pop_back();
    return out;
}

std::string name_from_js(std::string_view source, const fs::path& path) {
    constexpr std::string_view marker = "name: \"";
    if (const auto at = source.find(marker); at != std::string_view::npos) {
        const auto begin = at + marker.size();
        if (const auto end = source.find('"', begin); end != std::string_view::npos) {
            std::string name = kebab_case(source.substr(begin, end - begin));
            if (!name.empty()) return name;
        }
    }

    std::string stem = path.stem().string();
    if (stem.size() > 4 && stem.compare(stem.size() - 4, 4, "Icon") == 0) {
        stem.resize(stem.size() - 4);
    }
    return kebab_case(stem);
}

bool is_js(const fs::path& path) {
    std::string ext = path.extension().string();
    std::transform(ext.begin(), ext.end(), ext.begin(),
                   [](unsigned char c) { return char(std::tolower(c)); });
    return ext == ".js";
}

// lucide-static -> lucide, @tabler/icons -> tabler, heroicons -> heroicons.
std::string derive_prefix(std::string_view package) {
    std::string scope;
    std::string name(package);

    if (!name.empty() && name.front() == '@') {
        const auto slash = name.find('/');
        if (slash != std::string::npos) {
            scope = name.substr(1, slash - 1);
            name = name.substr(slash + 1);
        } else {
            // @proicons is a single-segment package name.
            name.erase(0, 1);
        }
    }

    for (const std::string_view suffix : {"-icons-react", "-icons-solid", "-icons", "-react",
                                          "-static", "-svg"}) {
        if (name.size() > suffix.size() &&
            name.compare(name.size() - suffix.size(), suffix.size(), suffix) == 0) {
            name.resize(name.size() - suffix.size());
            break;
        }
    }

    if ((name == "icon" || name == "icons" || name == "react" || name == "vue" ||
         name == "svelte" || name.empty()) &&
        !scope.empty()) {
        name = scope;
    }
    return normalize(name.empty() ? "icons" : name);
}

bool is_svg(const fs::path& path) {
    std::string ext = path.extension().string();
    std::transform(ext.begin(), ext.end(), ext.begin(),
                   [](unsigned char c) { return char(std::tolower(c)); });
    return ext == ".svg";
}

} // namespace

std::string read_svg(std::string_view path) {
    if (path.empty()) return {};
    const std::string source = read_asset(path);
    if (source.empty()) return {};
    if (source.find("<svg") != std::string::npos) return source;
    return svg_from_js(source);
}

const std::string& missing_svg() {
    static const std::string svg =
        R"(<svg xmlns="http://www.w3.org/2000/svg" width="24" height="24" viewBox="0 0 24 24" fill="none" stroke="#ffffff" stroke-width="2" stroke-linecap="round" stroke-linejoin="round"><circle cx="12" cy="12" r="9"/><path d="M9.7 9a2.4 2.4 0 1 1 3.3 2.2c-.7.3-1 1-1 1.8"/><path d="M12 17h.01"/></svg>)";
    return svg;
}

IconPack& IconPack::instance() {
    static IconPack pack;
    return pack;
}

bool IconPack::add_alias(std::string_view alias, std::string_view canonical) {
    const std::string key = normalize(alias);
    if (key.empty()) return false;
    return m_aliases.emplace(key, std::string(canonical)).second;
}

bool IconPack::add(std::string_view name, std::string_view svg) {
    const std::string canonical = normalize(name);
    if (canonical.empty() || svg.empty()) return false;
    if (m_entries.find(canonical) != m_entries.end()) return false;

    Entry entry;
    entry.svg.assign(svg);
    m_entries.emplace(canonical, std::move(entry));
    m_aliases[canonical] = canonical;
    m_canonical.push_back(canonical);
    return true;
}

bool IconPack::add_path(std::string_view name, std::string_view path) {
    const std::string canonical = normalize(name);
    if (canonical.empty() || path.empty()) return false;
    if (m_entries.find(canonical) != m_entries.end()) return false;

    Entry entry;
    entry.path.assign(path);
    m_entries.emplace(canonical, std::move(entry));
    m_aliases[canonical] = canonical;
    m_canonical.push_back(canonical);
    return true;
}

const std::string* IconPack::find(std::string_view name) {
    discover_once();

    const std::string key = normalize(name);
    if (key.empty()) return nullptr;

    const auto alias = m_aliases.find(key);
    if (alias == m_aliases.end()) return nullptr;

    const auto entry = m_entries.find(alias->second);
    if (entry == m_entries.end()) return nullptr;

    // Inline SVGs are already resident; file-backed ones load on first use.
    if (!entry->second.svg.empty()) return &entry->second.svg;
    if (entry->second.failed) return nullptr;

    std::string svg = read_asset(entry->second.path);
    if (svg.empty()) {
        entry->second.failed = true;
        return nullptr;
    }
    entry->second.svg = std::move(svg);
    return &entry->second.svg;
}

std::vector<std::string> IconPack::names() const {
    std::vector<std::string> out = m_canonical;
    std::sort(out.begin(), out.end());
    return out;
}

void IconPack::clear() {
    m_aliases.clear();
    m_entries.clear();
    m_canonical.clear();
    m_discovered = false;
}

void IconPack::discover_once() {
    if (m_discovered) return;
    m_discovered = true;

    const char* configured = std::getenv("BAMBOO_NODE_MODULES");
    load_node_modules(configured && *configured ? configured : "node_modules");
}

std::size_t IconPack::load_directory(std::string_view directory, std::string_view prefix) {
    const fs::path root(directory);
    std::error_code ec;
    if (!fs::is_directory(root, ec)) return 0;

    std::string pack = normalize(prefix);
    if (pack.empty()) pack = derive_prefix(root.filename().string());

    std::size_t added = 0;
    fs::recursive_directory_iterator it(root, fs::directory_options::skip_permission_denied, ec);
    if (ec) return 0;

    for (const fs::recursive_directory_iterator end; it != end; it.increment(ec)) {
        if (ec) {
            ec.clear();
            continue;
        }
        const fs::directory_entry& entry = *it;
        if (!entry.is_regular_file(ec)) continue;

        bool file_backed = false;
        std::string svg;
        std::string base;
        if (is_svg(entry.path())) {
            // Path-only registration: contents are read on first find(). File
            // names already give the canonical name, so no read is needed here.
            file_backed = true;
            base = entry.path().stem().string();
        } else if (is_js(entry.path())) {
            const std::string source = read_file(entry.path());
            svg = svg_from_js(source);
            if (svg.empty()) continue;
            base = name_from_js(source, entry.path());
        } else {
            continue;
        }
        if (base.empty() || (!file_backed && svg.empty())) continue;

        // lexically_relative only rewrites the path; fs::relative stats and
        // canonicalizes every entry, which dominated large icon packages.
        fs::path relative = entry.path().lexically_relative(root);
        if (relative.empty()) relative = entry.path().filename();
        relative.replace_extension();
        std::string rel = relative.generic_string();

        // Variant packages (heroicons/24/outline/home.svg) reuse basenames. The
        // relative path stays available as the unambiguous alias.
        std::string canonical = pack + ":" + base;
        if (m_aliases.find(normalize(canonical)) != m_aliases.end()) {
            canonical = pack + ":" + rel;
        }
        const bool registered = file_backed ? add_path(canonical, entry.path().string())
                                            : add(canonical, svg);
        if (!registered) continue;
        ++added;

        add_alias(base, canonical);
        if (rel != base) add_alias(pack + ":" + rel, canonical);
    }

    if (added > 0) BAMBOO_INFO("Icons: %zu from %s (prefix %s)", added, root.string().c_str(),
                               pack.c_str());
    return added;
}

std::size_t IconPack::load_package(std::string_view package_dir, std::string_view prefix) {
    return load_directory(package_dir, prefix);
}

std::size_t IconPack::load_node_modules(std::string_view root) {
    // An explicit node_modules load satisfies the implicit discovery that
    // find() performs. Without this, every first find() scanned all packages a
    // second time and doubled startup cost for icon-heavy windows.
    m_discovered = true;

    const fs::path modules(root);
    std::error_code ec;
    if (!fs::is_directory(modules, ec)) return 0;

    std::size_t added = 0;
    for (const fs::directory_entry& entry :
         fs::directory_iterator(modules, fs::directory_options::skip_permission_denied, ec)) {
        if (ec) break;
        if (!entry.is_directory(ec)) continue;

        const std::string name = entry.path().filename().string();
        if (name.empty() || name.front() == '.') continue;

        if (name.front() == '@') {
            // Some packages are single-segment scopes: @proicons/*.svg.
            bool direct_svg = false;
            for (const fs::directory_entry& child :
                 fs::directory_iterator(entry.path(),
                                        fs::directory_options::skip_permission_denied, ec)) {
                if (ec) break;
                if (child.is_regular_file(ec) &&
                    (is_svg(child.path()) || is_js(child.path()))) {
                    direct_svg = true;
                    break;
                }
            }
            if (direct_svg) {
                added += load_directory(entry.path().string(), derive_prefix(name));
                continue;
            }

            for (const fs::directory_entry& scoped :
                 fs::directory_iterator(entry.path(),
                                        fs::directory_options::skip_permission_denied, ec)) {
                if (ec) break;
                if (!scoped.is_directory(ec)) continue;
                const std::string package = name + "/" + scoped.path().filename().string();
                const std::string path = scoped.path().string();
                added += load_directory(path, derive_prefix(package));
            }
            continue;
        }

        const std::string path = entry.path().string();
        added += load_directory(path, derive_prefix(name));
    }

    if (added > 0) {
        BAMBOO_INFO("Icons: %zu from node_modules at %s", added, modules.string().c_str());
    }
    return added;
}

} // namespace bamboo::icons
