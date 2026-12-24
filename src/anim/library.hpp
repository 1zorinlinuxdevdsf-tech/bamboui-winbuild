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
#include <bamboo/anim/AnimClip.hpp>

#include <filesystem>
#include <map>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace bamboo::anim {

// Path + document pairs baked into the binary by cmake/BambooAnims.cmake: the
// global clips of assets/anim and the per-component clips of components/*/anim.
// Embedding keeps a component's own animation with the component.
struct SourceJson {
    const char* path = "";
    std::string_view json{};
};

std::span<const SourceJson> embedded_clips();

// Every clip the process knows. The embedded set loads first; a file on disk
// with the same id replaces it, which is how an app or a designer retunes a
// shipped animation without rebuilding.
class Library {
public:
    // Scans the embedded set plus, when it exists, `<root>/anim`. An empty root
    // looks next to the executable and under the current directory.
    void load(std::string_view asset_root = {});

    // Rescans the roots and rebuilds the library only when a JSON changed.
    // A malformed edit keeps the last good clip for that file.
    bool reload_if_changed();

    [[nodiscard]] const Clip* find(std::string_view id) const;
    [[nodiscard]] std::vector<const Clip*> clips() const;
    [[nodiscard]] size_t size() const { return m_clips.size(); }
    void clear() { m_clips.clear(); m_hashes.clear(); m_roots.clear(); }

private:
    struct DiskFile {
        std::string path;
        std::string text;
        std::string hash;
    };

    [[nodiscard]] std::vector<DiskFile> scan() const;
    void apply(const std::vector<DiskFile>& files);
    void insert(Clip clip, bool override_existing);

    std::map<std::string, Clip, std::less<>> m_clips;
    std::vector<std::filesystem::path> m_roots;
    std::map<std::string, std::string, std::less<>> m_hashes;
};

} // namespace bamboo::anim
