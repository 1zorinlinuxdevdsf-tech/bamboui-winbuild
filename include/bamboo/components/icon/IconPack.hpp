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
#include <cstddef>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace bamboo::icons {

// A name -> SVG registry. Packages are just folders of .svg files, which is how
// React icon packages such as lucide-static, @tabler/icons and heroicons ship.
//
//   icons::load_node_modules("node_modules");
//   Element home = icon::build(IconProps{.name = "lucide:house"});
//
// Names are case-insensitive. Every file gets a "pack:name" alias plus a bare
// name when it is unambiguous, so "house", "House" and "lucide:house" work.
class IconPack {
public:
    IconPack() = default;

    // Scans direct and scoped packages under `root` (normally node_modules).
    // Returns the number of newly registered icon files.
    std::size_t load_node_modules(std::string_view root = "node_modules");

    // Scans one package/folder recursively. An empty prefix is derived from the
    // folder name.
    std::size_t load_package(std::string_view package_dir, std::string_view prefix = {});
    std::size_t load_directory(std::string_view directory, std::string_view prefix = {});

    // Adds a raw SVG under an explicit name. Returns false when it already exists.
    bool add(std::string_view name, std::string_view svg);

    // Resolves a name. On the first call this also discovers ./node_modules (or
    // BAMBOO_NODE_MODULES when set), so installed icon packages just work.
    const std::string* find(std::string_view name);

    // Canonical names, sorted.
    std::vector<std::string> names() const;

    // Number of unique SVG files (aliases are not counted).
    std::size_t size() const { return m_canonical.size(); }

    void clear();

    static IconPack& instance();

private:
    // SVGs are stored as file paths and read on first use. A UI typically
    // renders a handful of icons out of thousands shipped in node_modules, so
    // eager reads put megabytes of unused markup on the heap.
    struct Entry {
        std::string path{};  // source file; empty for inline (add()) SVGs
        std::string svg{};   // loaded lazily for path entries
        bool failed = false; // read failed; don't retry every frame
    };

    bool add_alias(std::string_view alias, std::string_view canonical);
    bool add_path(std::string_view name, std::string_view path);
    void discover_once();

    std::unordered_map<std::string, std::string> m_aliases; // alias -> canonical
    std::unordered_map<std::string, Entry> m_entries;       // canonical -> SVG
    std::vector<std::string> m_canonical;
    bool m_discovered = false;
};

// Reads one SVG file, or one JS module with an embedded base64 SVG preview.
// Returns an empty string when the file is missing or has no SVG.
std::string read_svg(std::string_view path);

// A visible placeholder used when a name cannot be resolved.
const std::string& missing_svg();

} // namespace bamboo::icons
