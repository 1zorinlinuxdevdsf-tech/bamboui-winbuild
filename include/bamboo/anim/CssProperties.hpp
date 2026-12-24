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
#include <bamboo/ui/clip_path.hpp>
#include <bamboo/ui/filter.hpp>
#include <bamboo/ui/paint.hpp>
#include <bamboo/ui/style.hpp>
#include <bamboo/ui/transform.hpp>

#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace bamboo::anim {

using ::bamboo::Transform2D;
using ::bamboo::TransformOp;
using ::bamboo::TransformValue;

// Animatable CSS properties BamboUI samples and writes into Style. Paint,
// layout and effect channels live in one registry so keyframes, transitions,
// the CSS converter and the JSON validator all agree on names and types.
enum class CssProperty : uint8_t {
    // legacy channels + paint
    OffsetX, OffsetY, Scale, Opacity, T,
    Transform,
    BackgroundColor, Color, BorderColor,
    BorderRadius, BoxShadow,
    Filter, BackdropFilter,
    BackgroundImage, ClipPath,
    // layout
    Width, Height, MinWidth, MinHeight, MaxWidth, MaxHeight,
    PaddingTop, PaddingRight, PaddingBottom, PaddingLeft,
    MarginTop, MarginRight, MarginBottom, MarginLeft,
    Top, Right, Bottom, Left,
    Gap, RowGap, ColumnGap,
    FlexBasis, FlexGrow, FlexShrink,
    FontSize, BorderWidth,
};

enum class CssValueKind : uint8_t {
    Number, Color, Radius, Shadow, Transform, Blur,
    Length,     // px / % / auto for layout geometry
    Filter,     // CSS filter chain
    ClipPath,   // basic shape
    Gradient,   // linear-gradient()/radial-gradient()
};

// CSS length value keeping px/percent/auto distinct until layout resolves it.
struct CssLength {
    enum class Unit : uint8_t { Px, Percent, Auto };
    float value = 0.0f;
    Unit unit = Unit::Px;
};

// Optional measurement context for interpolating length keywords like auto.
// CssLayout fills the intrinsic box before sampling; without it auto behaves
// as 0px (and the model still round-trips).
struct CssLengthContext {
    float reference_w = 0.0f; // containing block width for percentages
    float reference_h = 0.0f;
    float auto_w = 0.0f;      // intrinsic target width/height for width/height
    float auto_h = 0.0f;
    bool valid = false;
};

struct CssValue {
    CssValueKind kind = CssValueKind::Number;
    float number = 0.0f;
    Color color{};
    Radius4 radius{};
    ShadowStack shadows{};
    TransformValue transform{};
    float blur = 0.0f;
    CssLength length{};
    FilterList filter{};
    ClipPath clip_path{};
    Gradient gradient{};
};

// Property registry: names, kinds, paint/layout classification and aliases.
std::optional<CssProperty> parse_css_property(std::string_view name);
[[nodiscard]] const char* css_property_name(CssProperty property);
[[nodiscard]] CssValueKind css_property_kind(CssProperty property);
// True when the property paints (any non-layout channel, including paint
// transforms and effects). Layout channels are handled separately.
[[nodiscard]] bool css_property_paints(CssProperty property);
[[nodiscard]] bool css_property_is_layout(CssProperty property);
[[nodiscard]] bool css_property_is_transform(CssProperty property);
// True when this property accepts the CSS `auto` keyword in keyframes.
[[nodiscard]] bool css_property_accepts_auto(CssProperty property);
// Every registered property, in registry order (data-driven tests/docs).
[[nodiscard]] const std::vector<CssProperty>& css_animatable_properties();

// Parses a declaration (longhand or shorthand padding/margin/inset/gap/border-
// width) into one or more typed values. Shorthand expansion lives here so the
// JSON runtime and the CSS converter never disagree.
struct CssDeclaration {
    CssProperty property = CssProperty::Opacity;
    CssValue value{};
};
std::optional<std::vector<CssDeclaration>> parse_css_declaration(
    std::string_view name, std::string_view text, std::string* error = nullptr,
    std::vector<std::string>* warnings = nullptr);

// Value parsing (CSS text: colors, lengths, transform lists, shadows, filter
// chains, clip-path, gradients).
std::optional<CssValue> parse_css_value(CssProperty property, std::string_view text,
                                       std::string* error = nullptr,
                                       std::vector<std::string>* warnings = nullptr);
std::optional<Color> parse_css_color(std::string_view text,
                                     std::string* error = nullptr);
std::optional<TransformValue> parse_transform_list(std::string_view text,
                                                   std::string* error = nullptr,
                                                   std::vector<std::string>* warnings = nullptr);
std::optional<Gradient> parse_css_gradient(std::string_view text,
                                           std::string* error = nullptr,
                                           std::vector<std::string>* warnings = nullptr);
[[nodiscard]] std::string gradient_to_css(const Gradient& gradient);

// Resolve a transform list to the canonical 2D transform (plus 3D state).
[[nodiscard]] Transform2D resolve_transform(const TransformValue& value);
// Allocation-free transform helpers for the paint-only sampler.
[[nodiscard]] bool transform_is_simple_2d(const TransformValue& value);
[[nodiscard]] bool style_transform_is_plain_2d(const Style& style);
[[nodiscard]] Transform2D style_transform_2d(const Style& style);
void write_style_transform_2d(Style& style, const Transform2D& t);
void add_style_transform_2d(Style& style, const Transform2D& a);
[[nodiscard]] bool try_interpolate_transform_2d(const TransformValue& a,
                                                const TransformValue& b, float t,
                                                Transform2D* result);
[[nodiscard]] TransformValue transform_value_from_2d(const Transform2D& value);
[[nodiscard]] bool transform_is_identity(const TransformValue& value);
[[nodiscard]] bool transform_has_3d(const TransformValue& value);

// Resolves auto lengths against a measurement context (no-op for other kinds).
[[nodiscard]] CssValue resolve_auto_length(CssProperty property, const CssValue& value,
                                           const CssLengthContext* context);
[[nodiscard]] CssValue resolve_length_reference(const CssProperty property,
                                                const CssValue& value, float reference);
[[nodiscard]] float css_length_px(const CssValue& value, float reference, float fallback);

// Interpolation/composition. The interpolation factor can overshoot when a
// cubic-bezier control point has y > 1.
[[nodiscard]] CssValue interpolate_css_value(CssProperty property, const CssValue& from,
                                             const CssValue& to, float t,
                                             const CssLengthContext* context = nullptr);
[[nodiscard]] CssValue add_css_value(CssProperty property, const CssValue& underlying,
                                     const CssValue& animated);
[[nodiscard]] CssValue accumulate_css_value(CssProperty property,
                                            const CssValue& underlying,
                                            const CssValue& animated);

// Bridge to Style: read the underlying value of a property, write a sampled
// value, and read/write the whole animatable set. base_w/base_h resolve
// percentage padding/margin/inset/gap/font-size for layout channels.
[[nodiscard]] CssValue read_css_property(const Style& style, CssProperty property);
void write_css_property(Style& style, CssProperty property, const CssValue& value,
                        float base_w = 0.0f, float base_h = 0.0f);
[[nodiscard]] std::map<CssProperty, CssValue> read_animatable_properties(const Style& style);
void write_animatable_properties(Style& style,
                                 const std::map<CssProperty, CssValue>& values);

} // namespace bamboo::anim
