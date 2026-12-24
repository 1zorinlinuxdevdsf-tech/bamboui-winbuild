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
// Public API of the scene3d component: render a Scene3D preset (or an app
// supplied scene) into a node box with Style, paint_hz and local damage.

#include <bamboo/scene3d/Scene3D.hpp>
#include <bamboo/scene3d/SceneLibrary.hpp>
#include <bamboo/ui/custom_paint.hpp>
#include <bamboo/ui/element.hpp>

#include <memory>
#include <string>
#include <string_view>

namespace bamboo::scene3d {

struct Scene3DProps {
    std::string preset = std::string(kDefaultScenePreset);
    float width = kDefaultSceneWidth;
    float height = kDefaultSceneHeight;
    float radius = 0.0f;
    float opacity = 1.0f;
    // < 0 = use scene manifest resolution_scale / paint_hz.
    float resolution_scale = -1.0f;
    float paint_hz = -1.0f;
    bool paused = false;
    float time_offset = 0.0f;
};

class Scene3DState final : public CustomPaintSource {
public:
    Scene3DState() = default;

    [[nodiscard]] CustomPaintKind kind() const override { return CustomPaintKind::Scene3D; }
    [[nodiscard]] uint64_t content_signature(double now_seconds) const override;
    [[nodiscard]] float paint_hz() const override { return m_paint_hz; }
    [[nodiscard]] bool animated() const override { return m_animated; }
    [[nodiscard]] bool failed() const override { return m_failed; }
    [[nodiscard]] const std::string& error() const override { return m_error; }

    [[nodiscard]] const std::string& preset() const { return m_preset; }
    [[nodiscard]] const Scene3D& scene() const { return *m_scene; }
    [[nodiscard]] float resolution_scale() const { return m_resolution_scale; }
    [[nodiscard]] float time_offset() const { return m_time_offset; }
    [[nodiscard]] bool has_scene() const { return bool(m_scene); }

private:
    friend std::shared_ptr<Scene3DState> make_state(const Scene3DProps&, const Scene3D*,
                                                    std::string*);
    std::string m_preset{};
    std::string m_error{};
    std::shared_ptr<const Scene3D> m_scene{};
    float m_resolution_scale = 1.0f;
    float m_paint_hz = 0.0f;
    float m_time_offset = 0.0f;
    bool m_animated = false;
    bool m_failed = false;
    uint64_t m_scene_hash = 0;
};

std::shared_ptr<Scene3DState> make_state(const Scene3DProps& props,
                                         const Scene3D* override_scene = nullptr,
                                         std::string* error = nullptr);
// Builds an element sized by props, carrying the Scene3D custom paint source.
Element build(const Scene3DProps& props, std::shared_ptr<Scene3DState> state = nullptr);
// Attaches an app-constructed Scene3D (shared ownership) to an element.
Element& attach(Element& element, std::shared_ptr<const Scene3D> scene,
                float resolution_scale = 1.0f, float paint_hz = kDefaultScenePaintHz,
                bool paused = false,
                float time_offset = 0.0f);
Element& attach(Element& element, std::shared_ptr<Scene3DState> state);

} // namespace bamboo::scene3d
