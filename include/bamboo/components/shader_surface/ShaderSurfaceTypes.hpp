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
#include <bamboo/ui/color.hpp>
#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace bamboo::shadersurface {

// Standard surface uniform block shared by every surface WGSL preset:
//   resolution, rect_size, time, scale, pointer, colors[4], params[16],
//   pointer_smooth (92 floats = 368 bytes, the legacy prefix), then the
//   extended interaction/state/time fields (20 floats):
//   pointer_vel, event, event_state, drag, timing (112 floats = 448 bytes).
inline constexpr int kSurfaceParamSlots = 16;
inline constexpr int kSurfaceColorSlots = 4;
inline constexpr int kSurfaceUniformFloatsLegacy = 92;
inline constexpr int kSurfaceUniformFloats = 112;
inline constexpr uint64_t kSurfaceUniformBytesLegacy =
    uint64_t(kSurfaceUniformFloatsLegacy) * sizeof(float);
inline constexpr uint64_t kSurfaceUniformBytes =
    uint64_t(kSurfaceUniformFloats) * sizeof(float);
inline constexpr int kSurfaceMaxStateTextures = 4;
inline constexpr int kSurfaceStateBindingBase = 3;
inline constexpr uint32_t kSurfaceMaxStateDimension = 2048;
inline constexpr uint32_t kSurfaceMaxStatePasses = 8;
inline constexpr int kSurfaceMaxPointerSubsteps = 16;
inline constexpr double kSurfaceMaxFrameDt = 0.05;
inline constexpr float kSurfaceResolutionScaleMin = 0.125f;
inline constexpr float kSurfaceResolutionScaleMax = 4.0f;
inline constexpr float kSurfaceDefaultWidth = 320.0f;
inline constexpr float kSurfaceDefaultHeight = 180.0f;
inline constexpr std::string_view kSurfaceDefaultPreset = "aurora";

enum class UniformType : uint8_t { Number, Color };

struct UniformSpec {
    std::string name{};
    UniformType type = UniformType::Number;
    float default_number = 0.0f;
    float min_value = -1.0e30f;
    float max_value = 1.0e30f;
    std::string default_color{};
    int slot = 0;
    int component = 0;
};

enum class StateTextureFormat : uint8_t { Rgba8Unorm, Rgba16Float };
enum class StateFilter : uint8_t { Nearest, Linear };
enum class StateWrap : uint8_t { Clamp, Repeat, Mirror };
enum class SurfacePassBlend : uint8_t { None, Alpha, Premultiplied, Additive };

// One persistent state texture bound at @group(0) @binding(3 + index) for
// every pass and for the final render pass. Fixed width/height win over
// width_scale/height_scale; scaled sizes are clamped to [1, max dimension].
struct SurfaceStateTextureSpec {
    std::string name{};
    StateTextureFormat format = StateTextureFormat::Rgba16Float;
    StateFilter filter = StateFilter::Nearest;
    StateWrap wrap = StateWrap::Clamp;
    uint32_t width = 0;
    uint32_t height = 0;
    float width_scale = 1.0f;
    float height_scale = 1.0f;
    bool init_one = false; // false = zero, true = (1,1,1,1)
};

// A state pass renders a fullscreen triangle into `target` (a declared state
// texture), reading the previous state at bindings 3.. and the shared
// uniforms. Passes run in declaration order before the final render pass.
struct SurfacePassSpec {
    std::string id{};
    std::string vertex_entry = "vs_main";
    std::string fragment_entry = "fs_main";
    std::string target{};
    SurfacePassBlend blend = SurfacePassBlend::None;
    bool clear = false;
};

struct PointerConfig {
    bool interactive = false;
    // "ease" (legacy exponential) or "spring" (stiffness/damping).
    bool spring = false;
    float ease = 0.0f;        // seconds, 0 = snap to pointer
    float enter_ease = 0.0f;  // seconds, 0 = point eases use pointer.ease
    float leave_ease = 0.0f;
    float stiffness = 0.0f;
    float damping = 0.0f;
    uint32_t substeps = 4;
};

struct TimeConfig {
    float speed = 1.0f;
    double offset = 0.0;
    double intro_ms = 0.0; // 0 = no intro (intro_progress = 1)
};

// Runtime snapshot read by the renderer each frame (state is shared and may
// be updated from host input callbacks between paints).
struct ShaderSurfaceControls {
    bool has_time_override = false;
    double time_override = 0.0;
    double time_offset = 0.0;
    float time_speed = 1.0f;
    bool paused = false;
    uint64_t reset_generation = 0;
    uint64_t intro_generation = 0;
};

enum class SurfaceEventKind : uint8_t {
    PointerMove,
    PointerDown,
    PointerUp,
    Click,
    Drag,
    Cancel,
};

// Normalized local pointer/click event (0..1 from the node's top-left).
// `time < 0` stamps the event with the host frame clock when it is consumed.
struct SurfaceEvent {
    SurfaceEventKind kind = SurfaceEventKind::Click;
    float x = 0.5f;
    float y = 0.5f;
    float strength = 1.0f;
    double time = -1.0;
};

struct ShaderSurfaceManifest {
    std::string id{};
    std::string name{};
    std::string description{};
    std::string attribution{};
    std::string license{};
    // "straight" (default) or "premultiplied": React Bits shaders emit
    // premultiplied RGBA, so the compositor must not multiply RGB by alpha
    // twice. Kept as data so any preset can declare its blend convention.
    std::string alpha_mode = "straight";
    bool premultiplied = false;
    bool pointer_interaction = false;
    PointerConfig pointer{};
    TimeConfig time{};
    std::string vertex_entry = "vs_main";
    std::string fragment_entry = "fs_main";
    float resolution_scale = 1.0f;
    float paint_hz = 0.0f;
    std::vector<UniformSpec> uniforms{};
    std::vector<SurfaceStateTextureSpec> state_textures{};
    std::vector<SurfacePassSpec> passes{};
    std::array<std::array<float, 4>, kSurfaceParamSlots> default_params{};
    std::string wgsl{};
    std::string source_path{};
    uint64_t asset_hash = 0;
    bool valid = false;

    [[nodiscard]] const UniformSpec* find_uniform(std::string_view key) const {
        for (const UniformSpec& u : uniforms) {
            if (u.name == key) return &u;
        }
        return nullptr;
    }
    [[nodiscard]] const SurfaceStateTextureSpec* find_state(std::string_view key) const {
        for (const SurfaceStateTextureSpec& s : state_textures) {
            if (s.name == key) return &s;
        }
        return nullptr;
    }
    [[nodiscard]] int state_index(std::string_view key) const {
        for (size_t i = 0; i < state_textures.size(); ++i) {
            if (state_textures[i].name == key) return int(i);
        }
        return -1;
    }
};

// Parses and validates one manifest + WGSL pair. Color defaults must be hex
// strings; slot/component pairs are unique; entry functions (final + every
// pass) must exist; state textures and pass targets are validated.
std::optional<ShaderSurfaceManifest> parse_manifest(std::string_view json,
                                                    std::string_view wgsl,
                                                    std::string* error = nullptr);

// Parses a hex color (#rgb/#rrggbb/#rrggbbaa) into normalized RGBA floats.
bool parse_hex_color(std::string_view text, std::array<float, 4>& out);

// Resolves "bg|surface|fg|primary|danger|success|border" theme tokens or hex
// into normalized RGBA. Returns false when the text is invalid.
bool resolve_color_text(std::string_view text, std::array<float, 4>& out);

// Convenience wrapper: resolves hex/theme token to Color, or returns fallback
// (normally a Theme token) when the text is empty or invalid.
Color resolve_color(std::string_view text, Color fallback);

} // namespace bamboo::shadersurface
