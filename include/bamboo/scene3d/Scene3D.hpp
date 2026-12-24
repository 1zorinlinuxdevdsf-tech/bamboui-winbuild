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
// Scene3D data model: camera, lights, materials and objects with optional
// instancing. Rendering lives in SceneRenderer (public GPU layer).

#include <bamboo/scene3d/Math3D.hpp>
#include <bamboo/scene3d/Mesh.hpp>
#include <bamboo/ui/color.hpp>

#include <array>
#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace bamboo::scene3d {

// Contract defaults shared by the data-driven scene/component schemas.
inline constexpr std::string_view kDefaultScenePreset = "demo_cube";
inline constexpr float kDefaultSceneWidth = 360.0f;
inline constexpr float kDefaultSceneHeight = 220.0f;
inline constexpr float kDefaultScenePaintHz = 60.0f;
inline constexpr float kSceneResolutionScaleMin = 0.25f;
inline constexpr float kSceneResolutionScaleMax = 2.0f;

enum class Projection : uint8_t { Perspective, Orthographic };

struct Camera {
    Projection projection = Projection::Perspective;
    float fov_deg = 45.0f;
    float ortho_height = 4.0f;
    float near_plane = 0.1f;
    float far_plane = 100.0f;
    Vec3 position{0.0f, 1.0f, 4.0f};
    Vec3 target{0.0f, 0.0f, 0.0f};
    Vec3 up{0.0f, 1.0f, 0.0f};

    [[nodiscard]] Mat4 view() const;
    [[nodiscard]] Mat4 projection_matrix(float aspect) const;
    [[nodiscard]] Mat4 view_projection(float aspect) const;
};

enum class LightType : uint8_t { Directional, Point };

struct Light {
    LightType type = LightType::Directional;
    Vec3 position{2.0f, 2.0f, 2.0f};
    Vec3 direction{0.4f, -1.0f, -0.35f};
    Color color = colors::white;
    float intensity = 1.0f;
    float range = 10.0f;
};

enum class MaterialKind : uint8_t { Unlit, Lit, Custom };

struct Material {
    MaterialKind kind = MaterialKind::Lit;
    Color color = colors::white;
    float metallic = 0.0f;
    float roughness = 0.5f;
    float emissive = 0.0f;
    // Custom fragment source: must define
    // `@fragment fn fs_main(in: VSOut) -> @location(0) vec4<f32>` and may use
    // the standard Scene3D prelude (scene/objects bindings, fs_lit/fs_unlit
    // helper functions returning vec4, VSOut).
    std::string fragment_wgsl{};
};

struct SceneObject {
    std::string name{};
    std::shared_ptr<const MeshData> mesh{};
    Material material{};
    Vec3 position{0.0f, 0.0f, 0.0f};
    Vec3 rotation{0.0f, 0.0f, 0.0f};  // initial degrees (X, Y, Z)
    Vec3 spin{0.0f, 0.0f, 0.0f};      // degrees per second (X, Y, Z)
    Vec3 scale{1.0f, 1.0f, 1.0f};
    std::array<float, 4> params{};
    // Optional instancing: each matrix is multiplied by the object's base
    // transform and rendered in one instanced draw call.
    std::vector<Mat4> instances{};

    [[nodiscard]] Mat4 model_matrix(float time_seconds) const;
};

struct Scene3D {
    std::string id{};
    Camera camera{};
    // Transparent by default: scenes that declare "background" in JSON get
    // an opaque clear; scenes without it leave the offscreen target
    // transparent so the UI surface behind the node shows through.
    Color background = colors::transparent;
    Color ambient = colors::white;
    float ambient_intensity = 0.2f;
    float resolution_scale = 1.0f;
    float paint_hz = kDefaultScenePaintHz;
    std::vector<Light> lights{};
    std::vector<SceneObject> objects{};

    [[nodiscard]] SceneObject* find_object(std::string_view name);
    [[nodiscard]] const SceneObject* find_object(std::string_view name) const;
    [[nodiscard]] size_t draw_instance_count() const;
};

} // namespace bamboo::scene3d
