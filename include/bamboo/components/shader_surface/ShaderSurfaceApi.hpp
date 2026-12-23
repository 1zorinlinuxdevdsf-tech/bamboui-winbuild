#pragma once
// Public API of the shader_surface component: submit a WGSL surface preset
// inside any node box, with data-driven uniforms and paint_hz scheduling.

#include <bamboo/components/shader_surface/ShaderSurfaceLibrary.hpp>
#include <bamboo/components/shader_surface/ShaderSurfaceTypes.hpp>
#include <bamboo/ui/custom_paint.hpp>
#include <bamboo/ui/element.hpp>

#include <array>
#include <map>
#include <memory>
#include <string>
#include <string_view>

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
};

// Persistent paint source attached to a node. Immutable once built; the
// renderer reads the resolved uniform block and schedule data.
class ShaderSurfaceState final : public CustomPaintSource {
public:
    ShaderSurfaceState() = default;

    [[nodiscard]] CustomPaintKind kind() const override {
        return CustomPaintKind::ShaderSurface;
    }
    [[nodiscard]] uint64_t content_signature(double now_seconds) const override;
    [[nodiscard]] float paint_hz() const override { return m_paint_hz; }
    [[nodiscard]] bool animated() const override { return m_animated; }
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

private:
    friend std::shared_ptr<ShaderSurfaceState> make_state(const ShaderSurfaceProps&,
                                                          std::string*);
    std::string m_preset{};
    std::string m_texture_path{};
    std::string m_error{};
    std::array<std::array<float, 4>, kSurfaceParamSlots> m_params{};
    const ShaderSurfaceManifest* m_manifest = nullptr;
    uint64_t m_manifest_hash = 0;
    float m_resolution_scale = 1.0f;
    float m_paint_hz = 0.0f;
    bool m_animated = false;
    bool m_pointer_follow = false;
    bool m_uses_pointer = false;
    bool m_failed = false;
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
