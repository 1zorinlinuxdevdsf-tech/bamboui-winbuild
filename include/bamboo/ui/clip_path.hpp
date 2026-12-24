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
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace bamboo {

// CSS clip-path basic shapes (CSS Masking Level 1). Lengths keep their unit so
// the renderer resolves percentages against the painted box and the sampler
// interpolates matching shapes property by property.
struct ClipLength {
    float value = 0.0f;
    bool percent = false;
};

struct ClipPoint {
    ClipLength x{};
    ClipLength y{};
};

enum class ClipPathKind : uint8_t { None, Inset, Circle, Ellipse, Polygon };

inline constexpr int kMaxClipPolygonPoints = 12;

struct ClipPath {
    ClipPathKind kind = ClipPathKind::None;
    // inset(): top, right, bottom, left.
    ClipLength inset[4]{};
    // circle(): centre + radius. ellipse(): centre + rx/ry.
    ClipLength cx{50.0f, true};
    ClipLength cy{50.0f, true};
    ClipLength rx{50.0f, true};
    ClipLength ry{50.0f, true};
    int point_count = 0;
    ClipPoint points[kMaxClipPolygonPoints]{};

    [[nodiscard]] bool enabled() const { return kind != ClipPathKind::None; }
};

// Resolved absolute-pixel geometry for one node box. Filled by resolve() and
// consumed by the shader/CPU tests; fixed POD, no allocations.
struct ResolvedClipPath {
    ClipPathKind kind = ClipPathKind::None;
    float inset[4] = {0.0f, 0.0f, 0.0f, 0.0f};
    float cx = 0.0f, cy = 0.0f, rx = 0.0f, ry = 0.0f;
    int point_count = 0;
    float points[kMaxClipPolygonPoints * 2]{};
};

std::optional<ClipPath> parse_clip_path(std::string_view text, std::string* error = nullptr,
                                        std::vector<std::string>* warnings = nullptr);
[[nodiscard]] std::string clip_path_to_css(const ClipPath& path);
[[nodiscard]] ClipPath interpolate_clip_path(const ClipPath& from, const ClipPath& to,
                                             float t);
[[nodiscard]] bool clip_paths_equal(const ClipPath& a, const ClipPath& b);
[[nodiscard]] ResolvedClipPath resolve_clip_path(const ClipPath& path, float width, float height);
// True when (x, y) in box-local pixels is inside the resolved clip shape.
[[nodiscard]] bool clip_path_contains(const ResolvedClipPath& path, float x, float y,
                                      float width, float height);

} // namespace bamboo
