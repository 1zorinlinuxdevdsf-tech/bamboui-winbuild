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
// Data-driven post-process effect manifests (shaders/effects/<id>/effect.json
// + WGSL passes), embedded by cmake/BambooShaders.cmake with hot reload.

#include <array>
#include <cstdint>
#include <filesystem>
#include <map>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace bamboo::effects {

inline constexpr int kPostParamSlots = 8;
inline constexpr int kPostMaxPasses = 12;
inline constexpr float kPostResolutionScaleMin = 0.125f;
inline constexpr float kPostResolutionScaleMax = 4.0f;

enum class PostUniformType : uint8_t { Number, Color };

struct PostUniformSpec {
    std::string name{};
    PostUniformType type = PostUniformType::Number;
    float default_number = 0.0f;
    float min_value = -1e30f;
    float max_value = 1e30f;
    std::string default_color{};
    int slot = 0;
    int component = 0;
};

struct PostEffectPass {
    std::string file_name{};
    std::string wgsl{};
    std::string vertex_entry = "vs_main";
    std::string fragment_entry = "fs_main";
};

struct EffectSourceFile {
    std::string name{};
    std::string wgsl{};
};

struct PostEffectManifest {
    std::string id{};
    std::string name{};
    std::string description{};
    std::string attribution{};
    std::string license{};
    float resolution_scale = 1.0f;
    std::vector<PostEffectPass> passes{};
    std::vector<PostUniformSpec> uniforms{};
    std::array<std::array<float, 4>, kPostParamSlots> default_params{};
    std::string source_path{};
    uint64_t asset_hash = 0;
    bool valid = false;

    [[nodiscard]] const PostUniformSpec* find_uniform(std::string_view key) const {
        for (const PostUniformSpec& u : uniforms) {
            if (u.name == key) return &u;
        }
        return nullptr;
    }
};

std::optional<PostEffectManifest> parse_post_effect_manifest(
    std::string_view json, std::span<const EffectSourceFile> source_files,
    std::string* error = nullptr);

bool resolve_post_color(std::string_view text, std::array<float, 4>& out);

class PostEffectLibrary {
public:
    void load(std::string_view asset_root = {});
    bool reload_if_changed();
    [[nodiscard]] const PostEffectManifest* find(std::string_view id) const;
    [[nodiscard]] std::vector<const PostEffectManifest*> effects() const;
    [[nodiscard]] uint64_t version() const { return m_version; }
    [[nodiscard]] size_t size() const { return m_effects.size(); }

private:
    struct DiskFile {
        std::string path{};
        std::string text{};
        std::string hash{};
    };
    [[nodiscard]] std::vector<DiskFile> scan() const;
    void apply(const std::vector<DiskFile>& files);

    std::map<std::string, PostEffectManifest, std::less<>> m_effects;
    std::vector<std::filesystem::path> m_roots;
    std::map<std::string, std::string, std::less<>> m_hashes;
    uint64_t m_version = 1;
};

PostEffectLibrary& library();
bool poll_assets(bool force = false);

} // namespace bamboo::effects
