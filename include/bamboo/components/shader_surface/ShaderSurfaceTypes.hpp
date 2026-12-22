#pragma once
#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace bamboo::shadersurface {

// Standard surface uniform block shared by every surface WGSL preset:
//   resolution, rect_size, time, scale, pointer, colors[4], params[8] (vec4).
inline constexpr int kSurfaceParamSlots = 8;
inline constexpr int kSurfaceColorSlots = 4;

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

} // namespace bamboo::shadersurface
