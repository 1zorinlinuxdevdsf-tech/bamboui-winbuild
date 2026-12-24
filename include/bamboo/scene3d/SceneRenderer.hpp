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
// Low-level Scene3D renderer built entirely on the public bamboo::gpu layer:
// vertex/index buffers, depth buffer, offscreen target, pipeline cache,
// data-driven materials (unlit/lit/custom fragment WGSL) and optional GPU
// instancing. Also serves as the "Canvas3D" low-level entry point.

#include <bamboo/gpu/Device.hpp>
#include <bamboo/gpu/OffscreenTarget.hpp>
#include <bamboo/scene3d/Scene3D.hpp>

#include <memory>
#include <string>

namespace bamboo::scene3d {

class SceneRenderer {
public:
    SceneRenderer();
    ~SceneRenderer();
    SceneRenderer(const SceneRenderer&) = delete;
    SceneRenderer& operator=(const SceneRenderer&) = delete;

    // Renders scene into target (must be RGBA8Unorm with depth enabled),
    // clearing to scene.background. Returns false on shader/pipeline/target
    // errors; diagnostics() holds the last compiler/validation message.
    bool render(const gpu::Device& device, gpu::OffscreenTarget& target,
                const Scene3D& scene, float time_seconds, std::string* error = nullptr);

    [[nodiscard]] const std::string& diagnostics() const;
    void reset();

private:
    struct Impl;
    std::shared_ptr<Impl> m_impl;
};

} // namespace bamboo::scene3d
