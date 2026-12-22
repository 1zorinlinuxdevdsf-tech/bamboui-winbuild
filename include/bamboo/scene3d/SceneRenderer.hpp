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
