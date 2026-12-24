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
// Public API of the shader_surface component: submit a WGSL surface preset
// inside any node box, with data-driven uniforms, state passes, pointer
// events/springs, deterministic time control and paint_hz scheduling.

#include <bamboo/components/shader_surface/ShaderSurfaceLibrary.hpp>
#include <bamboo/components/shader_surface/ShaderSurfaceTypes.hpp>
#include <bamboo/ui/custom_paint.hpp>
#include <bamboo/ui/element.hpp>

#include <array>
#include <atomic>
#include <deque>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <string_view>
#include <vector>

namespace bamboo::shadersurface {

struct ShaderSurfaceProps {
    std::string preset = std::string(kSurfaceDefaultPreset);
    float width = kSurfaceDefaultWidth;
    float height = kSurfaceDefaultHeight;
    float radius = 0.0f;
    float opacity = 1.0f;
    // < 0 = use manifest resolution_scale, else override (validated 0.125..4).
    float resolution_scale = -1.0f;
    // < 0 = use manifest paint_hz, 0 = static, > 0 = animated cadence.
    float paint_hz = -1.0f;
    bool paused = false;
    bool pointer_follow = false;
    // Optional image bound to surface_tex (texture_2d<f32>) in the preset WGSL.
    std::string texture{};
    // Uniform overrides by manifest name. Numbers and color strings (hex or
    // theme token) are validated/clamped against the preset schema.
    std::map<std::string, double, std::less<>> numbers{};
    std::map<std::string, std::string, std::less<>> colors{};
    // Deterministic time controls (host API overrides manifest time.*).
    // time_override < 0 keeps the host clock; >= 0 seeks deterministically.
    double time_override = -1.0;
    double time_offset = 0.0;
    float time_speed = 1.0f;
};

// Persistent paint source attached to a node. Uniform params are immutable
// once built; interaction/time controls are thread-safe mutable state.
class ShaderSurfaceState final : public CustomPaintSource {
public:
    ShaderSurfaceState() = default;

    [[nodiscard]] CustomPaintKind kind() const override {
        return CustomPaintKind::ShaderSurface;
    }
    [[nodiscard]] uint64_t content_signature(double now_seconds) const override;
    [[nodiscard]] float paint_hz() const override { return m_paint_hz; }
    [[nodiscard]] bool animated() const override;
    [[nodiscard]] bool uses_pointer() const override { return m_uses_pointer; }
    [[nodiscard]] bool failed() const override { return m_failed; }
    [[nodiscard]] const std::string& error() const override { return m_error; }

    [[nodiscard]] const std::string& preset() const { return m_preset; }
    [[nodiscard]] const std::string& texture_path() const { return m_texture_path; }
    [[nodiscard]] const std::array<std::array<float, 4>, kSurfaceParamSlots>& params() const {
        return m_params;
    }
    [[nodiscard]] float resolution_scale() const { return m_resolution_scale; }
    [[nodiscard]] uint64_t manifest_hash() const { return m_manifest_hash; }
    [[nodiscard]] const ShaderSurfaceManifest* manifest() const { return m_manifest; }
    [[nodiscard]] uint64_t instance_id() const { return m_instance_id; }

    // ── Interaction API (normalized local 0..1 from the node top-left) ───
    // Events are queued and consumed deterministically by the next rendered
    // frame of this surface (host clock or time_override).
    void push_event(const SurfaceEvent& event);
    void pointer_move(float x, float y, float strength = 1.0f);
    void pointer_down(float x, float y);
    void pointer_up(float x, float y);
    void click(float x = 0.5f, float y = 0.5f, float strength = 1.0f);
    void drag(float x, float y);
    void cancel_pointer();
    // Latest hover position tracked by the component's hover callbacks.
    void set_pointer_hint(float x, float y, bool inside);
    [[nodiscard]] bool pointer_hint(float& x, float& y) const;

    // ── Time / state API ──────────────────────────────────────────────────
    // Seeks the surface clock (seconds) deterministically; dt between frames
    // stays clamped. clear_time_override() returns to the host clock.
    void set_time_override(double seconds);
    void clear_time_override();
    void set_time_offset(double seconds);
    void set_time_speed(float speed);
    // Freezes the local clock/physics (dt = 0); a time override still seeks.
    void set_paused(bool paused);
    [[nodiscard]] bool paused() const;
    // Restarts the preset intro at the current clock time.
    void restart_intro();
    // Clears all state textures (ping-pong buffers) on the next rendered frame.
    void reset_state();

    // ── Renderer/runtime plumbing ─────────────────────────────────────────
    [[nodiscard]] ShaderSurfaceControls runtime_controls() const;
    [[nodiscard]] std::vector<SurfaceEvent> take_events() const;

private:
    friend std::shared_ptr<ShaderSurfaceState> make_state(const ShaderSurfaceProps&,
                                                          std::string*);
    std::string m_preset{};
    std::string m_texture_path{};
    std::string m_error{};
    std::array<std::array<float, 4>, kSurfaceParamSlots> m_params{};
    const ShaderSurfaceManifest* m_manifest = nullptr;
    uint64_t m_manifest_hash = 0;
    uint64_t m_instance_id = 0;
    float m_resolution_scale = 1.0f;
    float m_paint_hz = 0.0f;
    bool m_animated = false;
    bool m_pointer_follow = false;
    bool m_uses_pointer = false;
    bool m_failed = false;

    mutable std::mutex m_mutex{};
    mutable std::atomic<uint64_t> m_event_serial{0};
    mutable std::deque<SurfaceEvent> m_events{};
    ShaderSurfaceControls m_controls{};
    float m_hint_x = 0.5f;
    float m_hint_y = 0.5f;
    bool m_hint_inside = false;
};

// Resolves props against the active library. Never throws: unknown presets or
// bad color/number props are clamped or reported via state->error()/failed().
std::shared_ptr<ShaderSurfaceState> make_state(const ShaderSurfaceProps& props,
                                               std::string* error = nullptr);

// Builds a sized element with the GPU surface attached (Style radius/opacity
// are honored; the node is also usable as a container with children).
Element build(const ShaderSurfaceProps& props,
              std::shared_ptr<ShaderSurfaceState> state = nullptr);
Element& attach(Element& element, std::shared_ptr<ShaderSurfaceState> state);

// Parses the registry `params` JSON string (object of uniform name -> number
// or color string) into the typed props maps.
bool parse_params_json(std::string_view json, ShaderSurfaceProps& out,
                       std::string* error = nullptr);

} // namespace bamboo::shadersurface
