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

#include <bamboo/components/scene3d/Scene3DApi.hpp>

#include <bamboo/core/log.hpp>

#include "../logic/Scene3DLogic.hpp"
#include "../syntax/Scene3DSyntax.hpp"

#include <cmath>

namespace bamboo::scene3d {

namespace {

uint64_t hash_text(std::string_view text, uint64_t seed = 1469598103934665603ull) {
    uint64_t h = seed;
    for (const unsigned char c : text) {
        h ^= uint64_t(c);
        h *= 1099511628211ull;
    }
    return h;
}

uint64_t hash_scene(const Scene3D& scene) {
    uint64_t h = hash_text(scene.id);
    auto mix = [&](uint64_t v) {
        h ^= v + 0x9e3779b97f4a7c15ull + (h << 6) + (h >> 2);
    };
    mix(uint64_t(scene.camera.projection));
    mix(uint64_t(std::lround(scene.camera.fov_deg * 100.0f)));
    for (const SceneObject& obj : scene.objects) {
        mix(hash_text(obj.name));
        mix(uint64_t(obj.material.kind));
        mix(hash_text(obj.material.fragment_wgsl));
        mix(uint64_t(std::lround(obj.params[0] * 1000.0f)));
        mix(uint64_t(obj.instances.size()));
    }
    return h;
}

bool any_spin(const Scene3D& scene) {
    for (const SceneObject& obj : scene.objects) {
        if (std::fabs(obj.spin.x) + std::fabs(obj.spin.y) + std::fabs(obj.spin.z) > 1e-5f)
            return true;
    }
    return false;
}

} // namespace

uint64_t Scene3DState::content_signature(double now_seconds) const {
    uint64_t h = m_scene_hash;
    auto mix = [&](uint64_t v) {
        h ^= v + 0x9e3779b97f4a7c15ull + (h << 6) + (h >> 2);
    };
    mix(hash_text(m_preset));
    mix(uint64_t(std::lround(m_resolution_scale * 1000.0f)));
    mix(uint64_t(std::lround(m_time_offset * 1000.0f)));
    if (m_animated && m_paint_hz > 0.0f) {
        const double t = std::max(0.0, now_seconds) + double(m_time_offset);
        mix(uint64_t(std::floor(t * double(m_paint_hz))));
    }
    return h;
}

std::shared_ptr<Scene3DState> make_state(const Scene3DProps& props, const Scene3D* override_scene,
                                         std::string* error) {
    auto state = std::make_shared<Scene3DState>();
    state->m_preset = props.preset;
    state->m_time_offset = props.time_offset;
    const Scene3D* scene = override_scene;
    if (!scene) {
        SceneLibrary& lib = library();
        if (lib.size() == 0) lib.load();
        scene = lib.find(props.preset);
    }
    if (!scene) {
        state->m_failed = true;
        state->m_error = "scene3d: unknown scene preset '" + props.preset + "'";
        if (error) *error = state->m_error;
        BAMBOO_ERROR("%s", state->m_error.c_str());
        return state;
    }
    state->m_scene = std::make_shared<Scene3D>(*scene);
    state->m_scene_hash = hash_scene(*state->m_scene);
    state->m_resolution_scale =
        props.resolution_scale > 0.0f
            ? std::clamp(props.resolution_scale, kSceneResolutionScaleMin,
                         kSceneResolutionScaleMax)
            : std::clamp(scene->resolution_scale, kSceneResolutionScaleMin,
                         kSceneResolutionScaleMax);
    const float hz = props.paint_hz >= 0.0f ? props.paint_hz : scene->paint_hz;
    state->m_paint_hz = std::max(0.0f, hz);
    state->m_animated = state->m_paint_hz > 0.0f && !props.paused && any_spin(*state->m_scene);
    return state;
}

Element& attach(Element& element, std::shared_ptr<const Scene3D> scene,
                float resolution_scale, float paint_hz, bool paused, float time_offset) {
    if (!element.valid()) return element;
    if (!scene) return element;
    Scene3DProps props;
    props.preset = scene->id;
    props.resolution_scale = resolution_scale;
    props.paint_hz = paint_hz;
    props.paused = paused;
    props.time_offset = time_offset;
    auto state = make_state(props, scene.get());
    element.custom_paint(std::move(state));
    return element;
}

Element& attach(Element& element, std::shared_ptr<Scene3DState> state) {
    if (!element.valid() || !state) return element;
    element.custom_paint(std::move(state));
    return element;
}

Element build(const Scene3DProps& props, std::shared_ptr<Scene3DState> state) {
    if (!state) state = make_state(props);
    Element root = bamboo::div();
    syntax::apply(root, props, state);
    return root;
}

} // namespace bamboo::scene3d
