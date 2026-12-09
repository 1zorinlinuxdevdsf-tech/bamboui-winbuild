#pragma once
#include <cstdint>

namespace bamboo {

constexpr float kAuto = -1.0e30f;

struct Length {
    enum class Unit : uint8_t { Auto, Px, Percent };

    float value = 0.0f;
    Unit unit = Unit::Auto;

    constexpr Length() = default;
    constexpr Length(float v, Unit u) : value(v), unit(u) {}

    [[nodiscard]] constexpr bool is_auto() const { return unit == Unit::Auto; }
    [[nodiscard]] constexpr bool is_definite() const { return unit != Unit::Auto; }
};

constexpr Length px(float v) { return {v, Length::Unit::Px}; }
constexpr Length pct(float v) { return {v, Length::Unit::Percent}; }
constexpr Length auto_length() { return {}; }

struct Edges {
    float top = 0.0f;
    float right = 0.0f;
    float bottom = 0.0f;
    float left = 0.0f;
};

constexpr Edges all(float v) { return {v, v, v, v}; }
constexpr Edges xy(float x, float y) { return {y, x, y, x}; }
constexpr Edges trbl(float t, float r, float b, float l) { return {t, r, b, l}; }

struct Radius4 {
    float tl = 0.0f;
    float tr = 0.0f;
    float br = 0.0f;
    float bl = 0.0f;
};

} // namespace bamboo
