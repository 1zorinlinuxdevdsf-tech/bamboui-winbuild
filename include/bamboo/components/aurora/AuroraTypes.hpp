#pragma once
#include <string>
#include <string_view>

namespace bamboo::aurora {

// Contract names shared by the registry adapter, the logic and the shader
// surface preset. The values themselves (defaults, ranges, colors) live in
// components/aurora/data/component.json and shaders/surfaces/aurora.json.
namespace contract {
inline constexpr std::string_view kComponentId = "aurora";
inline constexpr std::string_view kSurfacePreset = "aurora";
inline constexpr std::string_view kWidth = "width";
inline constexpr std::string_view kHeight = "height";
inline constexpr std::string_view kRadius = "radius";
inline constexpr std::string_view kOpacity = "opacity";
inline constexpr std::string_view kColorA = "color_a";
inline constexpr std::string_view kColorB = "color_b";
inline constexpr std::string_view kColorC = "color_c";
inline constexpr std::string_view kBackground = "background";
inline constexpr std::string_view kSpeed = "speed";
inline constexpr std::string_view kAmplitude = "amplitude";
inline constexpr std::string_view kDensity = "density";
inline constexpr std::string_view kIntensity = "intensity";
inline constexpr std::string_view kPaintHz = "paint_hz";
inline constexpr std::string_view kPaused = "paused";
inline constexpr std::string_view kPointerFollow = "pointer_follow";
} // namespace contract

struct AuroraProps {
    float width = 360.0f;
    float height = 200.0f;
    float radius = 0.0f;
    float opacity = 1.0f;
    // Empty color strings inherit the theme token / shader_surface preset
    // default (the registry supplies the manifest defaults as data).
    std::string color_a{};
    std::string color_b{};
    std::string color_c{};
    std::string background{};
    float speed = 0.45f;
    float amplitude = 0.34f;
    float density = 2.3f;
    float intensity = 1.0f;
    float paint_hz = -1.0f;
    bool paused = false;
    bool pointer_follow = false;
};

} // namespace bamboo::aurora
