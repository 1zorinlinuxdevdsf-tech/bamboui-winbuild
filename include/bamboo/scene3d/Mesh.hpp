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
// CPU meshes for Scene3D: procedural primitives and a compact OBJ loader.

#include <bamboo/scene3d/Math3D.hpp>

#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace bamboo::scene3d {

struct Vertex {
    float px = 0.0f, py = 0.0f, pz = 0.0f;
    float nx = 0.0f, ny = 1.0f, nz = 0.0f;
    float u = 0.0f, v = 0.0f;
};

struct MeshData {
    std::string name{};
    std::vector<Vertex> vertices{};
    std::vector<uint32_t> indices{};

    [[nodiscard]] bool valid() const {
        return !vertices.empty() && !indices.empty() && indices.size() % 3 == 0;
    }
    [[nodiscard]] size_t triangle_count() const { return indices.size() / 3; }
};

namespace mesh {

// Vertical XY quad centred at origin, normal +Z.
MeshData quad(float width = 1.0f, float height = 1.0f);
// Axis-aligned cube, outward CCW faces.
MeshData cube(float size = 1.0f);
// Horizontal XZ plane (y = 0), normal +Y, subdivided into segments^2 quads.
MeshData plane(float size = 2.0f, int segments = 1);
// UV sphere.
MeshData sphere(float radius = 1.0f, int segments = 24, int rings = 16);
// Flat XZ grid made of thin quads (line-like), useful as a floor reference.
MeshData grid(float size = 2.0f, int cells = 8, float thickness = 0.02f);

// Minimal Wavefront OBJ parser: supports v, vt, vn and f (triangles/quads,
// polygons triangulated as a fan, negative indices, v/vt/vn forms). Missing
// normals are generated from face winding.
std::optional<MeshData> from_obj(std::string_view text, std::string* error = nullptr);

// Shared primitive lookup used by scene presets.
std::shared_ptr<const MeshData> primitive(std::string_view name);

} // namespace mesh
} // namespace bamboo::scene3d
