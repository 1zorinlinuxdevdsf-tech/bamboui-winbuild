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
//   resolution, rect_size, time, scale, pointer, colors[4], params[8] (vec4).
inline constexpr int kSurfaceParamSlots = 16;
inline constexpr int kSurfaceColorSlots = 4;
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
    // Optional generic pointer easing state maintained by the renderer when
    // pointer_interaction is enabled. Values live as manifest metadata.
    bool pointer_interaction = false;
    float pointer_ease = 0.0f;        // seconds, 0 = snap to pointer
    float pointer_enter_ease = 0.0f;  // seconds, 0 = pointer_ease
    float pointer_leave_ease = 0.0f;  // seconds, 0 = pointer_ease
    std::string vertex_entry = "vs_main";
    std::string fragment_entry = "fs_main";
    float resolution_scale = 1.0f;
    float paint_hz = 0.0f;
    std::vector<UniformSpec> uniforms{};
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
};

// Parses and validates one manifest + WGSL pair. Color defaults must be hex
// strings; slot/component pairs are unique; entry functions must exist.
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
