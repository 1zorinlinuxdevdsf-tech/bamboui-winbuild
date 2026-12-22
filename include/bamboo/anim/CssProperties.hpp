#pragma once
#include <bamboo/ui/style.hpp>

#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace bamboo::anim {

// Animatable CSS properties BamboUI can paint (or keep as transform state).
// The registry is the single name <-> channel/style mapping used by keyframes,
// transitions and the CSS converter.
enum class CssProperty : uint8_t {
    OffsetX, OffsetY, Scale, Opacity, T,
    Transform,
    BackgroundColor, Color, BorderColor,
    BorderRadius, BoxShadow,
    Filter, BackdropFilter,
};

enum class CssValueKind : uint8_t { Number, Color, Radius, Shadow, Transform, Blur };

struct TransformOp {
    enum class Kind : uint8_t { Translate, Scale, Rotate, Skew, Matrix };
    Kind kind = Kind::Translate;
    float x = 0.0f;
    float y = 0.0f;
    bool x_percent = false;
    bool y_percent = false;
    float a = 1.0f, b = 0.0f, c = 0.0f, d = 1.0f, e = 0.0f, f = 0.0f;
};

struct TransformValue {
    std::vector<TransformOp> ops;
};

// Resolved 2D transform. Painting uses translation (px / percent of own box)
// and scale about the centre; rotation and skew are kept as state and exposed
// for components (the rect/glyph renderer is axis-aligned and does not paint
// arbitrary rotation, documented in docs/guides/css-animations.md).
struct Transform2D {
    float tx_px = 0.0f;
    float ty_px = 0.0f;
    float tx_pct = 0.0f;
    float ty_pct = 0.0f;
    float scale_x = 1.0f;
    float scale_y = 1.0f;
    float rotate_deg = 0.0f;
    float skew_x_deg = 0.0f;
    float skew_y_deg = 0.0f;
};

struct CssValue {
    CssValueKind kind = CssValueKind::Number;
    float number = 0.0f;
    Color color{};
    Radius4 radius{};
    ShadowStack shadows{};
    TransformValue transform{};
    float blur = 0.0f;
};

// Property registry: names, kinds and aliases.
std::optional<CssProperty> parse_css_property(std::string_view name);
[[nodiscard]] const char* css_property_name(CssProperty property);
[[nodiscard]] CssValueKind css_property_kind(CssProperty property);
[[nodiscard]] bool css_property_paints(CssProperty property);
[[nodiscard]] bool css_property_is_transform(CssProperty property);

// Value parsing (CSS text: colors, lengths, transform lists, shadows, blur).
std::optional<CssValue> parse_css_value(CssProperty property, std::string_view text,
                                       std::string* error = nullptr,
                                       std::vector<std::string>* warnings = nullptr);
std::optional<Color> parse_css_color(std::string_view text,
                                     std::string* error = nullptr);
std::optional<TransformValue> parse_transform_list(std::string_view text,
                                                   std::string* error = nullptr,
                                                   std::vector<std::string>* warnings = nullptr);

// Resolve a transform list to the canonical 2D transform.
[[nodiscard]] Transform2D resolve_transform(const TransformValue& value);
[[nodiscard]] TransformValue transform_value_from_2d(const Transform2D& value);
[[nodiscard]] bool transform_is_identity(const TransformValue& value);

// Interpolation/composition. The interpolation factor can overshoot when a
// cubic-bezier control point has y > 1.
[[nodiscard]] CssValue interpolate_css_value(CssProperty property, const CssValue& from,
                                             const CssValue& to, float t);
[[nodiscard]] CssValue add_css_value(CssProperty property, const CssValue& underlying,
                                     const CssValue& animated);
[[nodiscard]] CssValue accumulate_css_value(CssProperty property,
                                            const CssValue& underlying,
                                            const CssValue& animated);

// Bridge to Style: read the underlying value of a property, write a sampled
// value, and read/write the whole animatable set.
[[nodiscard]] CssValue read_css_property(const Style& style, CssProperty property);
void write_css_property(Style& style, CssProperty property, const CssValue& value);
[[nodiscard]] std::map<CssProperty, CssValue> read_animatable_properties(const Style& style);
void write_animatable_properties(Style& style,
                                 const std::map<CssProperty, CssValue>& values);

} // namespace bamboo::anim
