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
// Declarative Canvas2D presets (canvas/<id>.json), validated/embedded by
// cmake/BambooShaders.cmake with optional disk hot reload. The JSON is a
// small command list executed against a Canvas2D instance.

#include <bamboo/canvas/Canvas2D.hpp>

#include <cstdint>
#include <filesystem>
#include <map>
#include <string>
#include <string_view>
#include <vector>

namespace bamboo::canvas {

inline constexpr float kDefaultCanvasWidth = 320.0f;
inline constexpr float kDefaultCanvasHeight = 180.0f;
inline constexpr float kDefaultCanvasRadius = 0.0f;
inline constexpr float kDefaultCanvasPaintHz = 0.0f;
inline constexpr std::string_view kDefaultCanvasPreset = "rings";

struct CanvasPreset {
    std::string id{};
    std::string name{};
    std::string description{};
    float width = kDefaultCanvasWidth;
    float height = kDefaultCanvasHeight;
    float radius = kDefaultCanvasRadius;
    float paint_hz = kDefaultCanvasPaintHz;
    std::string json{};
    std::string source_path{};
    bool valid = false;
};

class CanvasPresetLibrary {
public:
    void load(std::string_view asset_root = {});
    bool reload_if_changed();
    [[nodiscard]] const CanvasPreset* find(std::string_view id) const;
    [[nodiscard]] std::vector<const CanvasPreset*> presets() const;
    [[nodiscard]] uint64_t version() const { return m_version; }
    [[nodiscard]] size_t size() const { return m_presets.size(); }

private:
    struct DiskFile {
        std::string path{};
        std::string text{};
        std::string hash{};
    };
    [[nodiscard]] std::vector<DiskFile> scan() const;
    void apply(const std::vector<DiskFile>& files);

    std::map<std::string, CanvasPreset, std::less<>> m_presets;
    std::vector<std::filesystem::path> m_roots;
    std::map<std::string, std::string, std::less<>> m_hashes;
    uint64_t m_version = 1;
};

CanvasPresetLibrary& library();
bool poll_assets(bool force = false);
// Clears `canvas` and executes the preset's command list. Returns false with
// a clear error on malformed JSON/unknown op/bad field.
bool apply_preset(Canvas2D& canvas, std::string_view json, std::string* error = nullptr);

} // namespace bamboo::canvas
