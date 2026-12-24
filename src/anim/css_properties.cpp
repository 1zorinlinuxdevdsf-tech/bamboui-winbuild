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

#include <bamboo/anim/CssProperties.hpp>

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <limits>

namespace bamboo::anim {

namespace {

constexpr float kPi = 3.14159265358979323846f;
constexpr float kDegToRad = kPi / 180.0f;

std::string_view trim(std::string_view text) {
    while (!text.empty() && std::isspace(static_cast<unsigned char>(text.front()))) {
        text.remove_prefix(1);
    }
    while (!text.empty() && std::isspace(static_cast<unsigned char>(text.back()))) {
        text.remove_suffix(1);
    }
    return text;
}

std::string lower(std::string_view text) {
    std::string out(text);
    std::transform(out.begin(), out.end(), out.begin(),
                   [](unsigned char c) { return char(std::tolower(c)); });
    return out;
}

std::vector<std::string_view> split_top_level(std::string_view text, char delim) {
    std::vector<std::string_view> out;
    int depth = 0;
    size_t start = 0;
    for (size_t i = 0; i <= text.size(); ++i) {
        const char c = i < text.size() ? text[i] : delim;
        if (c == '(') ++depth;
        else if (c == ')' && depth > 0) --depth;
        if (i == text.size() || (c == delim && depth == 0)) {
            out.push_back(trim(text.substr(start, i - start)));
            start = i + 1;
        }
    }
    return out;
}

std::vector<std::string_view> split_ws(std::string_view text) {
    std::vector<std::string_view> out;
    size_t i = 0;
    while (i < text.size()) {
        while (i < text.size() && std::isspace(static_cast<unsigned char>(text[i]))) ++i;
        if (i >= text.size()) break;
        size_t start = i;
        int depth = 0;
        while (i < text.size()) {
            const char c = text[i];
            if (c == '(') ++depth;
            else if (c == ')' && depth > 0) --depth;
            if (depth == 0 && std::isspace(static_cast<unsigned char>(c))) break;
            ++i;
        }
        out.push_back(text.substr(start, i - start));
    }
    return out;
}

bool parse_float(std::string_view text, float* out) {
    const std::string copy(trim(text));
    if (copy.empty()) return false;
    char* end = nullptr;
    const double value = std::strtod(copy.c_str(), &end);
    if (!end || *end != 0 || !std::isfinite(value)) return false;
    *out = float(value);
    return true;
}

bool parse_number_list(std::string_view inner, std::vector<float>* out) {
    out->clear();
    for (const std::string_view part : split_top_level(inner, ',')) {
        float value = 0.0f;
        if (!parse_float(part, &value)) return false;
        out->push_back(value);
    }
    return true;
}

struct Length {
    float value = 0.0f;
    bool percent = false;
    bool valid = false;
};

Length parse_length(std::string_view text) {
    text = trim(text);
    Length out;
    if (text.empty()) return out;
    if (text.back() == '%') {
        float v = 0.0f;
        if (!parse_float(text.substr(0, text.size() - 1), &v)) return out;
        out.value = v;
        out.percent = true;
        out.valid = true;
        return out;
    }
    if (text.size() > 2 && (text.substr(text.size() - 2) == "px" ||
                            text.substr(text.size() - 2) == "PX")) {
        float v = 0.0f;
        if (!parse_float(text.substr(0, text.size() - 2), &v)) return out;
        out.value = v;
        out.valid = true;
        return out;
    }
    float v = 0.0f;
    if (parse_float(text, &v) && std::fabs(v) < 1e-6f) {
        out.value = 0.0f;
        out.valid = true;
    }
    return out;
}

bool parse_angle_deg(std::string_view text, float* out) {
    text = trim(text);
    if (text.empty()) return false;
    const std::string low = lower(text);
    float factor = 1.0f;
    size_t suffix = 0;
    if (low.size() >= 3 && low.substr(low.size() - 3) == "deg") {
        suffix = 3;
        factor = 1.0f;
    } else if (low.size() >= 3 && low.substr(low.size() - 3) == "rad") {
        suffix = 3;
        factor = 180.0f / kPi;
    } else if (low.size() >= 4 && low.substr(low.size() - 4) == "turn") {
        suffix = 4;
        factor = 360.0f;
    } else if (low.size() >= 4 && low.substr(low.size() - 4) == "grad") {
        suffix = 4;
        factor = 0.9f;
    }
    float value = 0.0f;
    if (!parse_float(text.substr(0, text.size() - suffix), &value)) return false;
    *out = value * factor;
    return true;
}

uint8_t clamp_channel(float v) {
    return uint8_t(std::clamp(v, 0.0f, 255.0f) + 0.5f);
}

std::optional<float> parse_color_component(std::string_view text, float scale) {
    text = trim(text);
    if (text.empty()) return std::nullopt;
    if (text.back() == '%') {
        float v = 0.0f;
        if (!parse_float(text.substr(0, text.size() - 1), &v)) return std::nullopt;
        return v * scale / 100.0f;
    }
    float v = 0.0f;
    if (!parse_float(text, &v)) return std::nullopt;
    return v;
}

struct NamedColor {
    std::string_view name;
    uint32_t rgb;
    uint8_t alpha;
};

constexpr NamedColor kNamedColors[] = {
    {"transparent", 0x000000, 0},
    {"black", 0x000000, 255},
    {"white", 0xffffff, 255},
    {"red", 0xff0000, 255},
    {"green", 0x008000, 255},
    {"blue", 0x0000ff, 255},
    {"gray", 0x808080, 255},
    {"grey", 0x808080, 255},
    {"yellow", 0xffff00, 255},
    {"orange", 0xffa500, 255},
    {"purple", 0x800080, 255},
    {"cyan", 0x00ffff, 255},
    {"magenta", 0xff00ff, 255},
};

// Affine 2x2 linear part in CSS matrix(a, b, c, d) convention:
// x' = a*x + c*y, y' = b*x + d*y.
struct Mat2 {
    float a = 1.0f, b = 0.0f, c = 0.0f, d = 1.0f;
};

Mat2 mul(const Mat2& x, const Mat2& y) {
    return Mat2{x.a * y.a + x.c * y.b, x.b * y.a + x.d * y.b,
                x.a * y.c + x.c * y.d, x.b * y.c + x.d * y.d};
}

void decompose_linear(const Mat2& m, float* sx, float* sy, float* rotate_deg,
                      float* skew_x_deg) {
    const float col1 = std::hypot(m.a, m.b);
    if (col1 < 1e-8f) {
        *sx = 0.0f;
        *sy = 0.0f;
        *rotate_deg = 0.0f;
        *skew_x_deg = 0.0f;
        return;
    }
    const float cos_t = m.a / col1;
    const float sin_t = m.b / col1;
    const float det = m.a * m.d - m.b * m.c;
    const float scale_y = det / col1;
    const float dot = cos_t * m.c + sin_t * m.d;
    const float shear = std::fabs(scale_y) > 1e-8f ? dot / scale_y : 0.0f;
    *sx = col1;
    *sy = scale_y;
    *rotate_deg = std::atan2(sin_t, cos_t) * 180.0f / kPi;
    *skew_x_deg = std::atan(shear) * 180.0f / kPi;
}

TransformOp make_translate(float x, float y, bool x_pct = false, bool y_pct = false) {
    TransformOp op;
    op.kind = TransformOp::Kind::Translate;
    op.x = x;
    op.y = y;
    op.x_percent = x_pct;
    op.y_percent = y_pct;
    return op;
}

TransformOp make_scale(float x, float y) {
    TransformOp op;
    op.kind = TransformOp::Kind::Scale;
    op.x = x;
    op.y = y;
    return op;
}

TransformOp make_rotate(float deg) {
    TransformOp op;
    op.kind = TransformOp::Kind::Rotate;
    op.x = deg;
    return op;
}

TransformOp make_skew(float ax, float ay) {
    TransformOp op;
    op.kind = TransformOp::Kind::Skew;
    op.x = ax;
    op.y = ay;
    return op;
}

TransformOp make_axis_angle(TransformOp::Kind kind, float deg) {
    TransformOp op;
    op.kind = kind;
    op.x = deg;
    return op;
}

TransformOp make_scalar(TransformOp::Kind kind, float v) {
    TransformOp op;
    op.kind = kind;
    op.x = v;
    return op;
}

float lerp(float a, float b, float t) { return a + (b - a) * t; }

Color lerp_color(const Color& a, const Color& b, float t) {
    return Color{clamp_channel(lerp(float(a.r), float(b.r), t)),
                 clamp_channel(lerp(float(a.g), float(b.g), t)),
                 clamp_channel(lerp(float(a.b), float(b.b), t)),
                 clamp_channel(lerp(float(a.a), float(b.a), t))};
}

TransformValue interpolate_transform(const TransformValue& a, const TransformValue& b, float t) {
    bool compatible = a.ops.size() == b.ops.size();
    if (compatible) {
        for (size_t i = 0; i < a.ops.size(); ++i) {
            if (a.ops[i].kind != b.ops[i].kind) {
                compatible = false;
                break;
            }
            if (a.ops[i].kind == TransformOp::Kind::Translate &&
                (a.ops[i].x_percent != b.ops[i].x_percent ||
                 a.ops[i].y_percent != b.ops[i].y_percent)) {
                compatible = false;
                break;
            }
        }
    }
    if (compatible) {
        TransformValue out;
        out.ops.reserve(a.ops.size());
        for (size_t i = 0; i < a.ops.size(); ++i) {
            const TransformOp& x = a.ops[i];
            const TransformOp& y = b.ops[i];
            TransformOp op = x;
            switch (x.kind) {
            case TransformOp::Kind::Translate:
            case TransformOp::Kind::Scale:
            case TransformOp::Kind::Skew:
                op.x = lerp(x.x, y.x, t);
                op.y = lerp(x.y, y.y, t);
                break;
            case TransformOp::Kind::Rotate:
            case TransformOp::Kind::RotateX:
            case TransformOp::Kind::RotateY:
            case TransformOp::Kind::RotateZ:
            case TransformOp::Kind::TranslateZ:
            case TransformOp::Kind::ScaleZ:
            case TransformOp::Kind::Perspective:
                op.x = lerp(x.x, y.x, t);
                break;
            case TransformOp::Kind::Matrix:
                op.a = lerp(x.a, y.a, t);
                op.b = lerp(x.b, y.b, t);
                op.c = lerp(x.c, y.c, t);
                op.d = lerp(x.d, y.d, t);
                op.e = lerp(x.e, y.e, t);
                op.f = lerp(x.f, y.f, t);
                break;
            case TransformOp::Kind::Matrix3d:
                for (int k = 0; k < 16; ++k) op.m[k] = lerp(x.m[k], y.m[k], t);
                break;
            }
            out.ops.push_back(op);
        }
        return out;
    }
    const Transform2D x = resolve_transform(a);
    const Transform2D y = resolve_transform(b);
    Transform2D out;
    out.tx_px = lerp(x.tx_px, y.tx_px, t);
    out.ty_px = lerp(x.ty_px, y.ty_px, t);
    out.tx_pct = lerp(x.tx_pct, y.tx_pct, t);
    out.ty_pct = lerp(x.ty_pct, y.ty_pct, t);
    out.translate_z = lerp(x.translate_z, y.translate_z, t);
    out.scale_x = lerp(x.scale_x, y.scale_x, t);
    out.scale_y = lerp(x.scale_y, y.scale_y, t);
    out.scale_z = lerp(x.scale_z, y.scale_z, t);
    out.rotate_x_deg = lerp(x.rotate_x_deg, y.rotate_x_deg, t);
    out.rotate_y_deg = lerp(x.rotate_y_deg, y.rotate_y_deg, t);
    out.perspective_px = lerp(x.perspective_px, y.perspective_px, t);
    float angle_delta = y.rotate_deg - x.rotate_deg;
    while (angle_delta > 180.0f) angle_delta -= 360.0f;
    while (angle_delta < -180.0f) angle_delta += 360.0f;
    out.rotate_deg = x.rotate_deg + angle_delta * t;
    out.skew_x_deg = lerp(x.skew_x_deg, y.skew_x_deg, t);
    out.skew_y_deg = lerp(x.skew_y_deg, y.skew_y_deg, t);
    return transform_value_from_2d(out);
}

TransformValue add_transforms(const TransformValue& underlying, const TransformValue& animated) {
    const Transform2D u = resolve_transform(underlying);
    const Transform2D a = resolve_transform(animated);
    Transform2D out = u;
    out.tx_px += a.tx_px;
    out.ty_px += a.ty_px;
    out.tx_pct += a.tx_pct;
    out.ty_pct += a.ty_pct;
    out.translate_z += a.translate_z;
    out.scale_x *= a.scale_x;
    out.scale_y *= a.scale_y;
    out.scale_z *= a.scale_z;
    out.rotate_deg += a.rotate_deg;
    out.rotate_x_deg += a.rotate_x_deg;
    out.rotate_y_deg += a.rotate_y_deg;
    out.skew_x_deg += a.skew_x_deg;
    out.skew_y_deg += a.skew_y_deg;
    out.perspective_px = a.perspective_px > 0.0f ? a.perspective_px : u.perspective_px;
    return transform_value_from_2d(out);
}

CssValue make_number(float value) {
    CssValue out;
    out.kind = CssValueKind::Number;
    out.number = value;
    return out;
}

CssValue make_color(Color color) {
    CssValue out;
    out.kind = CssValueKind::Color;
    out.color = color;
    return out;
}

std::optional<CssValue> parse_shadows(std::string_view text, std::string* error,
                                      std::vector<std::string>* warnings) {
    CssValue out;
    out.kind = CssValueKind::Shadow;
    const std::string_view source = trim(text);
    if (source.empty() || lower(source) == "none") return out;
    for (const std::string_view part : split_top_level(source, ',')) {
        if (out.shadows.count >= kMaxShadowLayers) {
            if (warnings) warnings->push_back("box-shadow: more than four layers truncated");
            break;
        }
        ShadowLayer layer;
        int lengths = 0;
        bool color_set = false;
        bool inset = false;
        for (const std::string_view token : split_ws(part)) {
            const std::string low = lower(token);
            if (low == "inset") {
                inset = true;
                continue;
            }
            const Length length = parse_length(token);
            if (length.valid) {
                const float v = length.value;
                if (lengths == 0) layer.dx = v;
                else if (lengths == 1) layer.dy = v;
                else if (lengths == 2) layer.blur = std::max(0.0f, v);
                else if (lengths == 3) layer.spread = v;
                ++lengths;
                continue;
            }
            std::string color_error;
            const auto color = parse_css_color(token, &color_error);
            if (color) {
                layer.color = *color;
                color_set = true;
                continue;
            }
            if (error) *error = "box-shadow: cannot parse '" + std::string(token) + "'";
            return std::nullopt;
        }
        if (inset) {
            if (warnings) warnings->push_back("box-shadow: inset shadows are not supported; layer dropped");
            continue;
        }
        if (lengths < 2) {
            if (error) *error = "box-shadow: needs at least offset-x and offset-y";
            return std::nullopt;
        }
        if (!color_set) layer.color = colors::transparent;
        out.shadows.layers[out.shadows.count++] = layer;
    }
    return out;
}

std::optional<CssValue> parse_filter_value(std::string_view text, std::string* error,
                                           std::vector<std::string>* warnings) {
    std::string filter_error;
    auto list = parse_filter_list(text, &filter_error, warnings);
    if (!list) {
        if (error) *error = filter_error;
        return std::nullopt;
    }
    CssValue out;
    out.kind = CssValueKind::Filter;
    out.filter = *list;
    out.blur = filter_total_blur(*list);
    return out;
}

std::optional<CssValue> parse_css_length_value(std::string_view text, bool allow_auto,
                                               std::string* error) {
    const std::string_view source = trim(text);
    CssValue out;
    out.kind = CssValueKind::Length;
    const std::string low = lower(source);
    if (low == "auto") {
        if (!allow_auto) {
            if (error) *error = "auto is not valid for this property";
            return std::nullopt;
        }
        out.length = CssLength{0.0f, CssLength::Unit::Auto};
        return out;
    }
    if (low == "none") {
        out.length = CssLength{0.0f, CssLength::Unit::Px};
        return out;
    }
    const Length length = parse_length(source);
    if (!length.valid) {
        if (error) *error = "expected a px length, percentage or number: '" + std::string(source) + "'";
        return std::nullopt;
    }
    out.length = CssLength{length.value, length.percent ? CssLength::Unit::Percent
                                                        : CssLength::Unit::Px};
    return out;
}

std::optional<CssValue> parse_radius(std::string_view text, std::string* error) {
    std::vector<Length> values;
    for (const std::string_view token : split_ws(text)) {
        const Length length = parse_length(token);
        if (!length.valid) {
            if (error) *error = "border-radius: invalid length '" + std::string(token) + "'";
            return std::nullopt;
        }
        values.push_back(length);
    }
    if (values.empty() || values.size() > 4) {
        if (error) *error = "border-radius takes one to four lengths";
        return std::nullopt;
    }
    float v[4] = {values[0].value, values[0].value, values[0].value, values[0].value};
    if (values.size() == 2) {
        v[0] = v[2] = values[0].value;
        v[1] = v[3] = values[1].value;
    } else if (values.size() == 3) {
        v[0] = values[0].value;
        v[1] = v[3] = values[1].value;
        v[2] = values[2].value;
    } else if (values.size() == 4) {
        for (int i = 0; i < 4; ++i) v[i] = values[i].value;
    }
    CssValue out;
    out.kind = CssValueKind::Radius;
    out.radius = Radius4{v[0], v[1], v[2], v[3]};
    return out;
}

} // namespace

namespace {

struct PropertyInfo {
    CssProperty property;
    const char* name;
    CssValueKind kind;
    bool layout;
    bool accepts_auto;
};

// The single source of truth for property names, value kinds and whether the
// channel drives layout (relayout) or paint. Ordered like the enum.
constexpr PropertyInfo kPropertyRegistry[] = {
    {CssProperty::OffsetX, "offset_x", CssValueKind::Number, false, false},
    {CssProperty::OffsetY, "offset_y", CssValueKind::Number, false, false},
    {CssProperty::Scale, "scale", CssValueKind::Number, false, false},
    {CssProperty::Opacity, "opacity", CssValueKind::Number, false, false},
    {CssProperty::T, "t", CssValueKind::Number, false, false},
    {CssProperty::Transform, "transform", CssValueKind::Transform, false, false},
    {CssProperty::BackgroundColor, "background-color", CssValueKind::Color, false, false},
    {CssProperty::Color, "color", CssValueKind::Color, false, false},
    {CssProperty::BorderColor, "border-color", CssValueKind::Color, false, false},
    {CssProperty::BorderRadius, "border-radius", CssValueKind::Radius, false, false},
    {CssProperty::BoxShadow, "box-shadow", CssValueKind::Shadow, false, false},
    {CssProperty::Filter, "filter", CssValueKind::Filter, false, false},
    {CssProperty::BackdropFilter, "backdrop-filter", CssValueKind::Filter, false, false},
    {CssProperty::BackgroundImage, "background-image", CssValueKind::Gradient, false, false},
    {CssProperty::ClipPath, "clip-path", CssValueKind::ClipPath, false, false},
    {CssProperty::Width, "width", CssValueKind::Length, true, true},
    {CssProperty::Height, "height", CssValueKind::Length, true, true},
    {CssProperty::MinWidth, "min-width", CssValueKind::Length, true, true},
    {CssProperty::MinHeight, "min-height", CssValueKind::Length, true, true},
    {CssProperty::MaxWidth, "max-width", CssValueKind::Length, true, true},
    {CssProperty::MaxHeight, "max-height", CssValueKind::Length, true, true},
    {CssProperty::PaddingTop, "padding-top", CssValueKind::Length, true, false},
    {CssProperty::PaddingRight, "padding-right", CssValueKind::Length, true, false},
    {CssProperty::PaddingBottom, "padding-bottom", CssValueKind::Length, true, false},
    {CssProperty::PaddingLeft, "padding-left", CssValueKind::Length, true, false},
    {CssProperty::MarginTop, "margin-top", CssValueKind::Length, true, true},
    {CssProperty::MarginRight, "margin-right", CssValueKind::Length, true, true},
    {CssProperty::MarginBottom, "margin-bottom", CssValueKind::Length, true, true},
    {CssProperty::MarginLeft, "margin-left", CssValueKind::Length, true, true},
    {CssProperty::Top, "top", CssValueKind::Length, true, true},
    {CssProperty::Right, "right", CssValueKind::Length, true, true},
    {CssProperty::Bottom, "bottom", CssValueKind::Length, true, true},
    {CssProperty::Left, "left", CssValueKind::Length, true, true},
    {CssProperty::Gap, "gap", CssValueKind::Length, true, false},
    {CssProperty::RowGap, "row-gap", CssValueKind::Length, true, false},
    {CssProperty::ColumnGap, "column-gap", CssValueKind::Length, true, false},
    {CssProperty::FlexBasis, "flex-basis", CssValueKind::Length, true, true},
    {CssProperty::FlexGrow, "flex-grow", CssValueKind::Number, true, false},
    {CssProperty::FlexShrink, "flex-shrink", CssValueKind::Number, true, false},
    {CssProperty::FontSize, "font-size", CssValueKind::Length, true, false},
    {CssProperty::BorderWidth, "border-width", CssValueKind::Length, true, false},
};

const PropertyInfo* property_info(CssProperty property) {
    for (const PropertyInfo& info : kPropertyRegistry) {
        if (info.property == property) return &info;
    }
    return nullptr;
}

} // namespace

std::optional<CssProperty> parse_css_property(std::string_view name) {
    const std::string key = lower(trim(name));
    if (key == "background") return CssProperty::BackgroundColor;
    if (key == "background-color") return CssProperty::BackgroundColor;
    if (key == "inset-inline" || key == "inset-block") return std::nullopt;
    for (const PropertyInfo& info : kPropertyRegistry) {
        if (key == info.name) return info.property;
    }
    return std::nullopt;
}

const char* css_property_name(CssProperty property) {
    const PropertyInfo* info = property_info(property);
    return info ? info->name : "unknown";
}

CssValueKind css_property_kind(CssProperty property) {
    const PropertyInfo* info = property_info(property);
    return info ? info->kind : CssValueKind::Number;
}

bool css_property_paints(CssProperty property) {
    return property != CssProperty::T;
}

bool css_property_is_layout(CssProperty property) {
    const PropertyInfo* info = property_info(property);
    return info && info->layout;
}

bool css_property_is_transform(CssProperty property) {
    return property == CssProperty::Transform || property == CssProperty::OffsetX ||
           property == CssProperty::OffsetY || property == CssProperty::Scale;
}

bool css_property_accepts_auto(CssProperty property) {
    const PropertyInfo* info = property_info(property);
    return info && info->accepts_auto;
}

const std::vector<CssProperty>& css_animatable_properties() {
    static const std::vector<CssProperty> list = [] {
        std::vector<CssProperty> out;
        for (const PropertyInfo& info : kPropertyRegistry) out.push_back(info.property);
        return out;
    }();
    return list;
}

std::optional<std::vector<CssDeclaration>> parse_css_declaration(
    std::string_view name, std::string_view text, std::string* error,
    std::vector<std::string>* warnings) {
    const std::string key = lower(trim(name));
    auto single = [&](CssProperty prop) -> std::optional<std::vector<CssDeclaration>> {
        auto value = parse_css_value(prop, text, error, warnings);
        if (!value) return std::nullopt;
        return std::vector<CssDeclaration>{{prop, *value}};
    };
    // Shorthand expansion (CSS box / gap / border-width syntax).
    if (key == "padding" || key == "margin" || key == "inset" || key == "border-width") {
        CssProperty sides[4];
        if (key == "padding") {
            sides[0] = CssProperty::PaddingTop; sides[1] = CssProperty::PaddingRight;
            sides[2] = CssProperty::PaddingBottom; sides[3] = CssProperty::PaddingLeft;
        } else if (key == "margin") {
            sides[0] = CssProperty::MarginTop; sides[1] = CssProperty::MarginRight;
            sides[2] = CssProperty::MarginBottom; sides[3] = CssProperty::MarginLeft;
        } else if (key == "inset") {
            sides[0] = CssProperty::Top; sides[1] = CssProperty::Right;
            sides[2] = CssProperty::Bottom; sides[3] = CssProperty::Left;
        } else {
            for (int i = 0; i < 4; ++i) sides[i] = CssProperty::BorderWidth;
        }
        const auto tokens = split_ws(text);
        if (tokens.empty() || tokens.size() > 4) {
            if (error) *error = key + ": expects one to four values";
            return std::nullopt;
        }
        const auto fail = [&](std::string msg) -> std::optional<std::vector<CssDeclaration>> {
            if (error) *error = std::move(msg);
            return std::nullopt;
        };
        std::vector<CssDeclaration> out;
        const bool allow_auto = key == "margin" || key == "inset";
        const int n = int(tokens.size());
        for (int side = 0; side < 4; ++side) {
            size_t index = 0;
            if (n == 1) index = 0;
            else if (n == 2) index = size_t(side % 2);
            else if (n == 3) index = side == 0 ? 0 : (side == 2 ? 2 : 1);
            else index = size_t(side);
            auto value = parse_css_length_value(tokens[index], allow_auto, error);
            if (!value) return fail(key + ": " + (error ? *error : "invalid value"));
            if (key == "border-width") {
                out.push_back(CssDeclaration{sides[side], *value});
            } else {
                out.push_back(CssDeclaration{sides[side], *value});
            }
        }
        if (key == "border-width") {
            // Only BorderWidth is registered; a shorthand sets all edges at
            // once but Style has one border_width, so collapse to the first
            // value (the parser rejects mixed sides via warning).
            std::vector<CssDeclaration> collapsed{out.front()};
            return collapsed;
        }
        return out;
    }
    if (key == "gap") {
        const auto tokens = split_ws(text);
        if (tokens.empty() || tokens.size() > 2) {
            if (error) *error = "gap expects one or two lengths";
            return std::nullopt;
        }
        auto row = parse_css_length_value(tokens[0], false, error);
        if (!row) return std::nullopt;
        auto col = tokens.size() == 2 ? parse_css_length_value(tokens[1], false, error) : row;
        if (!col) return std::nullopt;
        return std::vector<CssDeclaration>{
            {CssProperty::RowGap, *row}, {CssProperty::ColumnGap, *col}};
    }
    if (key == "all") {
        if (error) *error = "all is not a single declaration value";
        return std::nullopt;
    }
    const auto prop = parse_css_property(key);
    if (!prop) {
        if (error) *error = "unknown property '" + std::string(name) + "'";
        return std::nullopt;
    }
    return single(*prop);
}

std::optional<Color> parse_css_color(std::string_view text, std::string* error) {
    const std::string_view value = trim(text);
    if (value.empty()) {
        if (error) *error = "empty color";
        return std::nullopt;
    }
    if (value.front() == '#') {
        const std::string_view hex = value.substr(1);
        const auto digit = [](char c) -> int {
            if (c >= '0' && c <= '9') return c - '0';
            if (c >= 'a' && c <= 'f') return c - 'a' + 10;
            if (c >= 'A' && c <= 'F') return c - 'A' + 10;
            return -1;
        };
        if (hex.size() == 3 || hex.size() == 4) {
            int v[4] = {0, 0, 0, 255};
            for (size_t i = 0; i < hex.size(); ++i) {
                const int d = digit(hex[i]);
                if (d < 0) {
                    if (error) *error = "invalid hex color";
                    return std::nullopt;
                }
                v[i] = d * 17;
            }
            return Color{uint8_t(v[0]), uint8_t(v[1]), uint8_t(v[2]), uint8_t(v[3])};
        }
        if (hex.size() == 6 || hex.size() == 8) {
            int v[4] = {0, 0, 0, 255};
            for (size_t i = 0; i < hex.size() / 2; ++i) {
                const int hi = digit(hex[i * 2]);
                const int lo = digit(hex[i * 2 + 1]);
                if (hi < 0 || lo < 0) {
                    if (error) *error = "invalid hex color";
                    return std::nullopt;
                }
                v[i] = hi * 16 + lo;
            }
            return Color{uint8_t(v[0]), uint8_t(v[1]), uint8_t(v[2]), uint8_t(v[3])};
        }
        if (error) *error = "hex color must be 3, 4, 6 or 8 digits";
        return std::nullopt;
    }
    const std::string key = lower(value);
    for (const NamedColor& named : kNamedColors) {
        if (named.name == key) {
            return Color{uint8_t((named.rgb >> 16) & 0xff), uint8_t((named.rgb >> 8) & 0xff),
                         uint8_t(named.rgb & 0xff), named.alpha};
        }
    }
    if (key.rfind("rgb(", 0) == 0 || key.rfind("rgba(", 0) == 0) {
        const bool alpha = key.rfind("rgba(", 0) == 0;
        const size_t open = key.find('(');
        const size_t close = value.rfind(')');
        if (close == std::string_view::npos) {
            if (error) *error = "unterminated rgb()";
            return std::nullopt;
        }
        const std::string_view inner = value.substr(open + 1, close - open - 1);
        std::vector<std::string_view> parts;
        if (inner.find(',') != std::string_view::npos) {
            parts = split_top_level(inner, ',');
        } else {
            for (const std::string_view token : split_ws(inner)) {
                if (token == "/") continue;
                if (const size_t slash = token.find('/'); slash != std::string_view::npos) {
                    parts.push_back(trim(token.substr(0, slash)));
                    parts.push_back(trim(token.substr(slash + 1)));
                } else {
                    parts.push_back(token);
                }
            }
        }
        const bool has_alpha = alpha || parts.size() == 4u;
        if (parts.size() != (has_alpha ? 4u : 3u)) {
            if (error) *error = "rgb() needs three channels (and alpha for rgba())";
            return std::nullopt;
        }
        const auto r = parse_color_component(parts[0], 255.0f);
        const auto g = parse_color_component(parts[1], 255.0f);
        const auto b = parse_color_component(parts[2], 255.0f);
        float a = 255.0f;
        if (has_alpha) {
            const std::string_view part = trim(parts[3]);
            if (!part.empty() && part.back() == '%') {
                const auto pct = parse_color_component(part, 255.0f);
                if (!pct) {
                    if (error) *error = "invalid alpha";
                    return std::nullopt;
                }
                a = *pct;
            } else {
                const auto parsed = parse_color_component(part, 1.0f);
                if (!parsed) {
                    if (error) *error = "invalid alpha";
                    return std::nullopt;
                }
                a = *parsed * 255.0f;
            }
        }
        if (!r || !g || !b) {
            if (error) *error = "invalid rgb() channel";
            return std::nullopt;
        }
        return Color{clamp_channel(*r), clamp_channel(*g), clamp_channel(*b), clamp_channel(a)};
    }
    if (error) *error = "unsupported color '" + std::string(value) + "'";
    return std::nullopt;
}

std::optional<TransformValue> parse_transform_list(std::string_view text,
                                                   std::string* error,
                                                   std::vector<std::string>* warnings) {
    TransformValue out;
    const std::string_view source = trim(text);
    if (source.empty() || lower(source) == "none") return out;
    size_t pos = 0;
    while (pos < source.size()) {
        while (pos < source.size() &&
               (std::isspace(static_cast<unsigned char>(source[pos])) || source[pos] == ',')) {
            ++pos;
        }
        if (pos >= source.size()) break;
        const size_t open = source.find('(', pos);
        if (open == std::string_view::npos) {
            if (error) *error = "transform function is missing '('";
            return std::nullopt;
        }
        const size_t close = source.find(')', open + 1);
        if (close == std::string_view::npos) {
            if (error) *error = "transform function is missing ')'";
            return std::nullopt;
        }
        const std::string name = lower(trim(source.substr(pos, open - pos)));
        const std::string_view inner = source.substr(open + 1, close - open - 1);
        const auto args = split_top_level(inner, ',');
        const auto fail = [&](std::string message) -> std::optional<TransformValue> {
            if (error) *error = std::move(message);
            return std::nullopt;
        };
        if (name == "translate" || name == "translatex" || name == "translatey" ||
            name == "translate3d") {
            if (args.empty() || args.size() > 3) return fail(name + "() argument count");
            Length lx{0, false, true};
            Length ly{0, false, true};
            Length lz{0, false, true};
            if (name == "translatex") {
                lx = parse_length(args[0]);
                if (!lx.valid) return fail("translatex() expects a length");
            } else if (name == "translatey") {
                ly = parse_length(args[0]);
                if (!ly.valid) return fail("translatey() expects a length");
            } else if (name == "translate") {
                lx = parse_length(args[0]);
                if (!lx.valid) return fail("translate() expects a length");
                if (args.size() >= 2) {
                    ly = parse_length(args[1]);
                    if (!ly.valid) return fail("translate() expects lengths");
                }
            } else {
                if (args.size() != 3) return fail("translate3d() expects three arguments");
                lx = parse_length(args[0]);
                ly = parse_length(args[1]);
                lz = parse_length(args[2]);
                if (!lx.valid || !ly.valid || !lz.valid)
                    return fail("translate3d() expects lengths");
                if (lz.percent) {
                    if (warnings) warnings->push_back("translate3d(): z percentage treated as px");
                }
            }
            if (lx.percent != ly.percent) {
                if (lx.value != 0.0f) out.ops.push_back(make_translate(lx.value, 0.0f, lx.percent, false));
                if (ly.value != 0.0f) out.ops.push_back(make_translate(0.0f, ly.value, false, ly.percent));
            } else {
                out.ops.push_back(make_translate(lx.value, ly.value, lx.percent, ly.percent));
            }
            if (lz.value != 0.0f) out.ops.push_back(make_scalar(TransformOp::Kind::TranslateZ, lz.value));
        } else if (name == "translatez") {
            if (args.size() != 1) return fail("translatez() expects one length");
            const Length lz = parse_length(args[0]);
            if (!lz.valid) return fail("translatez() expects a length");
            out.ops.push_back(make_scalar(TransformOp::Kind::TranslateZ, lz.value));
        } else if (name == "scale" || name == "scalex" || name == "scaley" ||
                   name == "scale3d" || name == "scalez") {
            if (name == "scale3d") {
                if (args.size() != 3) return fail("scale3d() expects three numbers");
                float sx = 1.0f, sy = 1.0f, sz = 1.0f;
                if (!parse_float(args[0], &sx) || !parse_float(args[1], &sy) ||
                    !parse_float(args[2], &sz))
                    return fail("scale3d() expects numbers");
                out.ops.push_back(make_scale(sx, sy));
                if (sz != 1.0f) out.ops.push_back(make_scalar(TransformOp::Kind::ScaleZ, sz));
            } else if (name == "scalez") {
                if (args.size() != 1) return fail("scalez() expects one number");
                float sz = 1.0f;
                if (!parse_float(args[0], &sz)) return fail("scalez() expects a number");
                out.ops.push_back(make_scalar(TransformOp::Kind::ScaleZ, sz));
            } else {
                if (args.empty() || args.size() > 2) return fail(name + "() argument count");
                float sx = 1.0f, sy = 1.0f;
                if (name == "scalex") {
                    if (!parse_float(args[0], &sx)) return fail("scalex() expects a number");
                    sy = 1.0f;
                } else if (name == "scaley") {
                    if (!parse_float(args[0], &sy)) return fail("scaley() expects a number");
                    sx = 1.0f;
                } else {
                    if (!parse_float(args[0], &sx)) return fail("scale() expects a number");
                    sy = sx;
                    if (args.size() == 2 && !parse_float(args[1], &sy))
                        return fail("scale() expects numbers");
                }
                out.ops.push_back(make_scale(sx, sy));
            }
        } else if (name == "rotate") {
            if (args.size() != 1) return fail("rotate() expects one angle");
            float deg = 0.0f;
            if (!parse_angle_deg(args[0], &deg)) return fail("rotate() expects an angle");
            out.ops.push_back(make_rotate(deg));
        } else if (name == "rotatex" || name == "rotatey" || name == "rotatez") {
            if (args.size() != 1) return fail(name + "() expects one angle");
            float deg = 0.0f;
            if (!parse_angle_deg(args[0], &deg)) return fail(name + "() expects an angle");
            const TransformOp::Kind kind = name == "rotatex" ? TransformOp::Kind::RotateX
                                          : name == "rotatey" ? TransformOp::Kind::RotateY
                                                              : TransformOp::Kind::RotateZ;
            out.ops.push_back(make_axis_angle(kind, deg));
        } else if (name == "skew" || name == "skewx" || name == "skewy") {
            if (args.empty() || args.size() > 2) return fail(name + "() argument count");
            float ax = 0.0f, ay = 0.0f;
            if (name == "skewx") {
                if (!parse_angle_deg(args[0], &ax)) return fail("skewx() expects an angle");
            } else if (name == "skewy") {
                if (!parse_angle_deg(args[0], &ay)) return fail("skewy() expects an angle");
            } else {
                if (!parse_angle_deg(args[0], &ax)) return fail("skew() expects angles");
                if (args.size() == 2 && !parse_angle_deg(args[1], &ay))
                    return fail("skew() expects angles");
            }
            out.ops.push_back(make_skew(ax, ay));
        } else if (name == "matrix") {
            std::vector<float> nums;
            if (!parse_number_list(inner, &nums) || nums.size() != 6)
                return fail("matrix() expects six numbers");
            TransformOp op;
            op.kind = TransformOp::Kind::Matrix;
            op.a = nums[0]; op.b = nums[1]; op.c = nums[2];
            op.d = nums[3]; op.e = nums[4]; op.f = nums[5];
            out.ops.push_back(op);
        } else if (name == "matrix3d") {
            std::vector<float> nums;
            if (!parse_number_list(inner, &nums) || nums.size() != 16)
                return fail("matrix3d() expects sixteen numbers");
            TransformOp op;
            op.kind = TransformOp::Kind::Matrix3d;
            for (int i = 0; i < 16; ++i) op.m[i] = nums[size_t(i)];
            out.ops.push_back(op);
        } else if (name == "perspective") {
            if (args.size() != 1) return fail("perspective() expects one length");
            const Length d = parse_length(args[0]);
            if (!d.valid || d.percent)
                return fail("perspective() expects a non-negative px length");
            if (d.value <= 0.0f) return fail("perspective() distance must be positive");
            out.ops.push_back(make_scalar(TransformOp::Kind::Perspective, d.value));
        } else {
            return fail("unsupported transform function '" + name + "()'");
        }
        pos = close + 1;
    }
    return out;
}

Transform2D resolve_transform_ops(const TransformOp* ops, size_t count) {
    Transform2D out;
    Mat2 linear;
    float tx_px = 0.0f, ty_px = 0.0f;
    float tx_pct = 0.0f, ty_pct = 0.0f;
    float direct_rotate = 0.0f;
    bool any_rotate = false;
    for (size_t op_i = 0; op_i < count; ++op_i) {
        const TransformOp& op = ops[op_i];
        switch (op.kind) {
        case TransformOp::Kind::Translate: {
            if (op.x_percent) tx_pct += op.x;
            else tx_px += linear.a * op.x;
            if (op.y_percent) ty_pct += op.y;
            else ty_px += linear.d * op.y;
            break;
        }
        case TransformOp::Kind::TranslateZ:
            out.translate_z += op.x;
            break;
        case TransformOp::Kind::Scale:
            linear = mul(linear, Mat2{op.x, 0.0f, 0.0f, op.y});
            break;
        case TransformOp::Kind::ScaleZ:
            out.scale_z *= op.x;
            break;
        case TransformOp::Kind::Rotate:
        case TransformOp::Kind::RotateZ: {
            const float rad = op.x * kDegToRad;
            const float cs = std::cos(rad);
            const float sn = std::sin(rad);
            linear = mul(linear, Mat2{cs, sn, -sn, cs});
            direct_rotate += op.x;
            any_rotate = true;
            break;
        }
        case TransformOp::Kind::RotateX:
            out.rotate_x_deg += op.x;
            break;
        case TransformOp::Kind::RotateY:
            out.rotate_y_deg += op.x;
            break;
        case TransformOp::Kind::Skew: {
            const float kx = std::tan(op.x * kDegToRad);
            const float ky = std::tan(op.y * kDegToRad);
            linear = mul(linear, Mat2{1.0f, ky, kx, 1.0f});
            break;
        }
        case TransformOp::Kind::Matrix: {
            tx_px += linear.a * op.e + linear.c * op.f;
            ty_px += linear.b * op.e + linear.d * op.f;
            linear = mul(linear, Mat2{op.a, op.b, op.c, op.d});
            break;
        }
        case TransformOp::Kind::Matrix3d: {
            const Mat4 m4 = Mat4::from_css_matrix3d(op.m);
            linear = mul(linear, Mat2{m4.m[0], m4.m[4], m4.m[1], m4.m[5]});
            tx_px += linear.a * m4.m[3] + linear.c * m4.m[7];
            ty_px += linear.b * m4.m[3] + linear.d * m4.m[7];
            break;
        }
        case TransformOp::Kind::Perspective:
            out.perspective_px = op.x;
            break;
        }
    }
    float sx = 1.0f, sy = 1.0f, rot = 0.0f, skew = 0.0f;
    decompose_linear(linear, &sx, &sy, &rot, &skew);
    if (any_rotate) {
        const float turns = std::round((direct_rotate - rot) / 360.0f);
        rot += turns * 360.0f;
    }
    out.tx_px = tx_px;
    out.ty_px = ty_px;
    out.tx_pct = tx_pct;
    out.ty_pct = ty_pct;
    out.scale_x = sx;
    out.scale_y = sy;
    out.rotate_deg = rot;
    out.skew_x_deg = skew;
    out.skew_y_deg = 0.0f;
    return out;
}

Transform2D resolve_transform(const TransformValue& value) {
    return resolve_transform_ops(value.ops.data(), value.ops.size());
}

TransformValue transform_value_from_2d(const Transform2D& value) {
    TransformValue out;
    if (value.tx_px != 0.0f || value.ty_px != 0.0f) {
        out.ops.push_back(make_translate(value.tx_px, value.ty_px, false, false));
    }
    if (value.tx_pct != 0.0f || value.ty_pct != 0.0f) {
        out.ops.push_back(make_translate(value.tx_pct, value.ty_pct, true, true));
    }
    if (value.rotate_deg != 0.0f) out.ops.push_back(make_rotate(value.rotate_deg));
    if (value.skew_x_deg != 0.0f) {
        out.ops.push_back(make_skew(value.skew_x_deg, 0.0f));
    }
    if (value.scale_x != 1.0f || value.scale_y != 1.0f) {
        out.ops.push_back(make_scale(value.scale_x, value.scale_y));
    }
    if (value.perspective_px > 0.0f)
        out.ops.push_back(make_scalar(TransformOp::Kind::Perspective, value.perspective_px));
    if (value.rotate_x_deg != 0.0f)
        out.ops.push_back(make_axis_angle(TransformOp::Kind::RotateX, value.rotate_x_deg));
    if (value.rotate_y_deg != 0.0f)
        out.ops.push_back(make_axis_angle(TransformOp::Kind::RotateY, value.rotate_y_deg));
    if (value.translate_z != 0.0f)
        out.ops.push_back(make_scalar(TransformOp::Kind::TranslateZ, value.translate_z));
    if (value.scale_z != 1.0f)
        out.ops.push_back(make_scalar(TransformOp::Kind::ScaleZ, value.scale_z));
    return out;
}

bool transform_is_identity(const TransformValue& value) {
    const Transform2D r = resolve_transform(value);
    return std::fabs(r.tx_px) < 1e-6f && std::fabs(r.ty_px) < 1e-6f &&
           std::fabs(r.tx_pct) < 1e-6f && std::fabs(r.ty_pct) < 1e-6f &&
           std::fabs(r.scale_x - 1.0f) < 1e-6f && std::fabs(r.scale_y - 1.0f) < 1e-6f &&
           std::fabs(r.rotate_deg) < 1e-6f && std::fabs(r.skew_x_deg) < 1e-6f &&
           std::fabs(r.translate_z) < 1e-6f && std::fabs(r.scale_z - 1.0f) < 1e-6f &&
           std::fabs(r.rotate_x_deg) < 1e-6f && std::fabs(r.rotate_y_deg) < 1e-6f &&
           std::fabs(r.perspective_px) < 1e-6f;
}

bool transform_has_3d(const TransformValue& value) {
    for (const TransformOp& op : value.ops) {
        switch (op.kind) {
        case TransformOp::Kind::TranslateZ:
        case TransformOp::Kind::RotateX:
        case TransformOp::Kind::RotateY:
        case TransformOp::Kind::RotateZ:
        case TransformOp::Kind::ScaleZ:
        case TransformOp::Kind::Perspective:
        case TransformOp::Kind::Matrix3d:
            return true;
        default:
            break;
        }
    }
    return false;
}

std::optional<Gradient> parse_css_gradient(std::string_view text, std::string* error,
                                           std::vector<std::string>* warnings) {
    const std::string source = lower(trim(text));
    Gradient out;
    if (source.empty() || source == "none") {
        out.enabled = false;
        return out;
    }
    const size_t open = source.find('(');
    if (open == std::string::npos || source.back() != ')') {
        if (error) *error = "background-image: expected linear-gradient() or radial-gradient()";
        return std::nullopt;
    }
    const std::string name(trim(source.substr(0, open)));
    const std::string_view inner = trim(std::string_view(source).substr(open + 1, source.size() - open - 2));
    out.enabled = true;
    out.kind = name == "radial-gradient" ? GradientKind::Radial : GradientKind::Linear;
    if (name != "linear-gradient" && name != "radial-gradient") {
        if (error) *error = "background-image: unsupported gradient '" + name + "'";
        return std::nullopt;
    }
    auto parts = split_top_level(inner, ',');
    if (parts.size() < 2) {
        if (error) *error = "gradient needs at least two colour stops";
        return std::nullopt;
    }
    size_t first_stop = 0;
    const std::string first = lower(trim(parts[0]));
    if (out.kind == GradientKind::Linear) {
        float angle = 180.0f; // CSS default: to bottom
        bool is_direction = false;
        if (first.rfind("to ", 0) == 0) {
            is_direction = true;
            const std::string dir(trim(first.substr(3)));
            if (dir == "right") angle = 0.0f;
            else if (dir == "bottom") angle = 90.0f;
            else if (dir == "left") angle = 180.0f;
            else if (dir == "top") angle = 270.0f;
            else if (dir == "right top" || dir == "top right") angle = 315.0f;
            else if (dir == "right bottom" || dir == "bottom right") angle = 45.0f;
            else if (dir == "left bottom" || dir == "bottom left") angle = 135.0f;
            else if (dir == "left top" || dir == "top left") angle = 225.0f;
            else {
                if (error) *error = "linear-gradient: unknown direction '" + dir + "'";
                return std::nullopt;
            }
        } else {
            float deg = 0.0f;
            if (parse_angle_deg(trim(parts[0]), &deg)) {
                is_direction = true;
                angle = deg;
            }
        }
        // Convert CSS angle (0 = up, 90 = right) to BamboUI angle (0 = right,
        // 90 = down): UI = CSS - 90.
        out.angle = angle - 90.0f;
        if (is_direction) first_stop = 1;
    } else {
        if (first.rfind("circle", 0) == 0 || first.rfind("ellipse", 0) == 0 ||
            first.find(" at ") != std::string::npos) {
            first_stop = 1;
            const std::string_view raw = trim(parts[0]);
            const std::string low_raw = lower(raw);
            const size_t at = low_raw.find(" at ");
            if (at != std::string::npos) {
                std::string_view pos = trim(raw.substr(at + 4));
                std::vector<std::string_view> toks = split_ws(pos);
                auto parse_pct = [](std::string_view t, float* v) {
                    if (t.empty() || t.back() != '%') return false;
                    return parse_float(t.substr(0, t.size() - 1), v);
                };
                if (toks.size() == 2) {
                    parse_pct(toks[0], &out.radial_cx);
                    parse_pct(toks[1], &out.radial_cy);
                }
            }
        }
        out.angle = 0.0f;
    }
    const size_t stop_count = parts.size() - first_stop;
    if (stop_count < 2) {
        if (error) *error = "gradient needs at least two colour stops";
        return std::nullopt;
    }
    int count = 0;
    int had_position = 0;
    for (size_t i = first_stop; i < parts.size(); ++i) {
        if (count >= kMaxGradientStops) {
            if (warnings) warnings->push_back("gradient: more than 16 stops truncated");
            break;
        }
        const std::string_view part = trim(parts[i]);
        const auto tokens = split_ws(part);
        if (tokens.empty()) {
            if (error) *error = "gradient: empty stop";
            return std::nullopt;
        }
        Color color{};
        size_t pos_index = 0;
        // Find the longest prefix that parses as a colour (functions contain
        // spaces in modern syntax, so try the whole token first, then pairs).
        bool color_ok = false;
        std::string color_error;
        for (size_t take = tokens.size(); take >= 1; --take) {
            std::string candidate;
            for (size_t k = 0; k < take; ++k) {
                if (k) candidate += ' ';
                candidate += tokens[k];
            }
            if (auto c = parse_css_color(candidate, &color_error)) {
                color = *c;
                pos_index = take;
                color_ok = true;
                break;
            }
        }
        if (!color_ok) {
            if (error) *error = "gradient: invalid colour in stop '" + std::string(part) + "'";
            return std::nullopt;
        }
        GradientStop stop;
        stop.color = color;
        if (pos_index < tokens.size()) {
            std::string_view p = tokens[pos_index];
            if (!p.empty() && p.back() == '%') {
                float v = 0.0f;
                if (parse_float(p.substr(0, p.size() - 1), &v)) {
                    stop.position = std::clamp(v / 100.0f, 0.0f, 1.0f);
                    stop.has_position = true;
                    ++had_position;
                }
            }
        }
        out.stops[count++] = stop;
    }
    out.stop_count = count;
    if (had_position == 0) {
        for (int i = 0; i < count; ++i) {
            out.stops[i].position = count > 1 ? float(i) / float(count - 1) : 0.0f;
            out.stops[i].has_position = true;
        }
    } else {
        // Fill missing positions by linear interpolation between explicit
        // neighbours, like CSS gradient stop fix-up.
        if (!out.stops[0].has_position) {
            out.stops[0].position = 0.0f;
            out.stops[0].has_position = true;
        }
        if (!out.stops[count - 1].has_position) {
            out.stops[count - 1].position = 1.0f;
            out.stops[count - 1].has_position = true;
        }
        for (int i = 1; i < count - 1; ++i) {
            if (out.stops[i].has_position) continue;
            int prev = i - 1;
            int next = i + 1;
            while (next < count && !out.stops[next].has_position) ++next;
            const float p0 = out.stops[prev].position;
            const float p1 = out.stops[next].position;
            out.stops[i].position = p0 + (p1 - p0) * float(i - prev) / float(next - prev);
            out.stops[i].has_position = true;
        }
    }
    out.from = out.stops[0].color;
    out.to = out.stops[count - 1].color;
    return out;
}

std::string gradient_to_css(const Gradient& gradient) {
    if (!gradient.enabled) return "none";
    std::string out = gradient.kind == GradientKind::Radial ? "radial-gradient(" : "linear-gradient(";
    char buf[128];
    if (gradient.kind == GradientKind::Linear) {
        std::snprintf(buf, sizeof(buf), "%.3gdeg, ", gradient.angle + 90.0f);
        out += buf;
    }
    const int count = gradient.stop_count > 0 ? gradient.stop_count : 2;
    for (int i = 0; i < count; ++i) {
        if (i > 0) out += ", ";
        const Color color = gradient.stop_count > 0
                                ? gradient.stops[i].color
                                : (i == 0 ? gradient.from : gradient.to);
        const float pos = gradient.stop_count > 0 ? gradient.stops[i].position
                                                  : (i == 0 ? 0.0f : 1.0f);
        std::snprintf(buf, sizeof(buf), "#%02x%02x%02x%02x %.3g%%", color.r, color.g,
                      color.b, color.a, pos * 100.0f);
        out += buf;
    }
    out += ")";
    return out;
}

std::optional<CssValue> parse_css_value(CssProperty property, std::string_view text,
                                       std::string* error,
                                       std::vector<std::string>* warnings) {
    const CssValueKind kind = css_property_kind(property);
    const std::string_view source = trim(text);
    if (source.empty()) {
        if (error) *error = "empty value for " + std::string(css_property_name(property));
        return std::nullopt;
    }
    if (kind == CssValueKind::Number) {
        float v = 0.0f;
        if (!source.empty() && source.back() == '%' && property == CssProperty::Opacity) {
            if (!parse_float(source.substr(0, source.size() - 1), &v)) {
                if (error) *error = "opacity expects a number";
                return std::nullopt;
            }
            v /= 100.0f;
        } else if (!parse_float(source, &v)) {
            if (error) *error = std::string(css_property_name(property)) + " expects a number";
            return std::nullopt;
        }
        if (property == CssProperty::FlexGrow || property == CssProperty::FlexShrink) {
            if (v < 0.0f) v = 0.0f;
        }
        return make_number(v);
    }
    if (kind == CssValueKind::Color) {
        const auto color = parse_css_color(source, error);
        if (!color) return std::nullopt;
        return make_color(*color);
    }
    if (kind == CssValueKind::Transform) {
        const auto transform = parse_transform_list(source, error, warnings);
        if (!transform) return std::nullopt;
        CssValue out;
        out.kind = CssValueKind::Transform;
        out.transform = *transform;
        return out;
    }
    if (kind == CssValueKind::Radius) {
        if (warnings && source.find('%') != std::string_view::npos) {
            warnings->push_back("border-radius: percentage values are resolved as px");
        }
        return parse_radius(source, error);
    }
    if (kind == CssValueKind::Shadow) return parse_shadows(source, error, warnings);
    if (kind == CssValueKind::Filter) return parse_filter_value(source, error, warnings);
    if (kind == CssValueKind::Length) {
        auto value = parse_css_length_value(source, css_property_accepts_auto(property), error);
        if (!value) return std::nullopt;
        if (property == CssProperty::FontSize || property == CssProperty::BorderWidth) {
            if (value->length.unit == CssLength::Unit::Percent) {
                if (property == CssProperty::BorderWidth) {
                    if (error) *error = "border-width does not accept percentages";
                    return std::nullopt;
                }
            }
        }
        return value;
    }
    if (kind == CssValueKind::ClipPath) {
        std::string clip_error;
        auto clip = parse_clip_path(source, &clip_error, warnings);
        if (!clip) {
            if (error) *error = clip_error;
            return std::nullopt;
        }
        CssValue out;
        out.kind = CssValueKind::ClipPath;
        out.clip_path = *clip;
        return out;
    }
    if (kind == CssValueKind::Gradient) {
        auto gradient = parse_css_gradient(source, error, warnings);
        if (!gradient) return std::nullopt;
        CssValue out;
        out.kind = CssValueKind::Gradient;
        out.gradient = *gradient;
        return out;
    }
    return std::nullopt;
}

CssValue interpolate_shadow_values(const CssValue& from, const CssValue& to, float t) {
    CssValue out;
    out.kind = CssValueKind::Shadow;
    const int count = std::min(kMaxShadowLayers,
                               std::max(from.shadows.count, to.shadows.count));
    out.shadows.count = count;
    for (int i = 0; i < count; ++i) {
        ShadowLayer a;
        a.dx = 0.0f; a.dy = 0.0f; a.blur = 0.0f; a.spread = 0.0f;
        a.spread_x = 0.0f; a.spread_y = 0.0f; a.opacity = 1.0f;
        a.color = colors::transparent;
        if (i < from.shadows.count) a = from.shadows.layers[i];
        ShadowLayer b;
        b.dx = 0.0f; b.dy = 0.0f; b.blur = 0.0f; b.spread = 0.0f;
        b.spread_x = 0.0f; b.spread_y = 0.0f; b.opacity = 1.0f;
        b.color = colors::transparent;
        if (i < to.shadows.count) b = to.shadows.layers[i];
        ShadowLayer layer;
        layer.dx = lerp(a.dx, b.dx, t);
        layer.dy = lerp(a.dy, b.dy, t);
        layer.blur = std::max(0.0f, lerp(a.blur, b.blur, t));
        layer.spread = lerp(a.spread, b.spread, t);
        layer.spread_x = lerp(a.spread_x, b.spread_x, t);
        layer.spread_y = lerp(a.spread_y, b.spread_y, t);
        layer.intensity = lerp(a.intensity, b.intensity, t);
        layer.opacity = lerp(a.opacity, b.opacity, t);
        layer.color = lerp_color(a.color, b.color, t);
        out.shadows.layers[i] = layer;
    }
    return out;
}

CssValue resolve_auto_length(CssProperty property, const CssValue& value,
                             const CssLengthContext* context) {
    if (value.kind != CssValueKind::Length) return value;
    if (value.length.unit != CssLength::Unit::Auto) return value;
    const float fallback = property == CssProperty::Height || property == CssProperty::MinHeight ||
                                   property == CssProperty::MaxHeight
                               ? (context ? context->auto_h : 0.0f)
                               : (context ? context->auto_w : 0.0f);
    CssValue out = value;
    out.length = CssLength{fallback, CssLength::Unit::Px};
    return out;
}

CssValue resolve_length_reference(CssProperty property, const CssValue& value,
                                  float reference) {
    (void)property;
    if (value.kind != CssValueKind::Length) return value;
    if (value.length.unit != CssLength::Unit::Percent) return value;
    CssValue out = value;
    out.length = CssLength{value.length.value * 0.01f * reference, CssLength::Unit::Px};
    return out;
}

float css_length_px(const CssValue& value, float reference, float fallback) {
    if (value.kind != CssValueKind::Length) return fallback;
    if (value.length.unit == CssLength::Unit::Auto) return fallback;
    if (value.length.unit == CssLength::Unit::Percent) {
        return reference > 0.0f ? value.length.value * 0.01f * reference : fallback;
    }
    return value.length.value;
}

namespace {

bool length_is_vertical(CssProperty property) {
    return property == CssProperty::Height || property == CssProperty::MinHeight ||
           property == CssProperty::MaxHeight || property == CssProperty::Top ||
           property == CssProperty::Bottom;
}

CssValue interpolate_length_value(CssProperty property, const CssValue& from,
                                  const CssValue& to, float t,
                                  const CssLengthContext* context) {
    auto axis_auto = [&]() {
        return length_is_vertical(property) ? (context ? context->auto_h : 0.0f)
                                            : (context ? context->auto_w : 0.0f);
    };
    auto axis_ref = [&]() {
        return length_is_vertical(property) ? (context ? context->reference_h : 0.0f)
                                            : (context ? context->reference_w : 0.0f);
    };
    auto as_px = [&](const CssLength& l, bool* ok) -> float {
        if (l.unit == CssLength::Unit::Auto) {
            if (!context || !context->valid) {
                *ok = false;
                return 0.0f;
            }
            return axis_auto();
        }
        if (l.unit == CssLength::Unit::Percent) {
            if (context && context->valid && axis_ref() > 0.0f) {
                return l.value * 0.01f * axis_ref();
            }
            return l.value;
        }
        return l.value;
    };
    bool ok_a = true, ok_b = true;
    const float a = as_px(from.length, &ok_a);
    const float b = as_px(to.length, &ok_b);
    CssValue out = from;
    out.kind = CssValueKind::Length;
    if (ok_a && ok_b && context && context->valid) {
        out.length = CssLength{a + (b - a) * t, CssLength::Unit::Px};
        return out;
    }
    if (from.length.unit == to.length.unit && ok_a && ok_b) {
        out.length = CssLength{a + (b - a) * t, from.length.unit};
        return out;
    }
    if (from.length.unit == CssLength::Unit::Auto || to.length.unit == CssLength::Unit::Auto) {
        return t < 0.5f ? from : to;
    }
    // Different relative units without a context: snap at the midpoint.
    if (from.length.unit != to.length.unit) return t < 0.5f ? from : to;
    out.length = CssLength{a + (b - a) * t, from.length.unit};
    return out;
}

Gradient interpolate_gradient(const Gradient& a, const Gradient& b, float t) {
    if (a.enabled != b.enabled) return t < 0.5f ? a : b;
    if (!a.enabled) return a;
    if (a.kind != b.kind) return t < 0.5f ? a : b;
    Gradient out = a;
    float delta = b.angle - a.angle;
    while (delta > 180.0f) delta -= 360.0f;
    while (delta < -180.0f) delta += 360.0f;
    out.angle = a.angle + delta * t;
    out.radial_cx = lerp(a.radial_cx, b.radial_cx, t);
    out.radial_cy = lerp(a.radial_cy, b.radial_cy, t);
    out.radial_rx = lerp(a.radial_rx, b.radial_rx, t);
    out.radial_ry = lerp(a.radial_ry, b.radial_ry, t);
    const int count = std::max(a.stop_count, b.stop_count);
    if (a.stop_count == 0 && b.stop_count == 0) {
        out.from = lerp_color(a.from, b.from, t);
        out.to = lerp_color(a.to, b.to, t);
        return out;
    }
    out.stop_count = std::min(count, kMaxGradientStops);
    for (int i = 0; i < out.stop_count; ++i) {
        auto stop_at = [](const Gradient& g, int idx) {
            GradientStop s;
            if (g.stop_count > 0) {
                const int n = g.stop_count;
                if (idx < n) return g.stops[idx];
                return g.stops[n - 1];
            }
            s.color = idx == 0 ? g.from : g.to;
            s.position = idx == 0 ? 0.0f : 1.0f;
            s.has_position = true;
            return s;
        };
        const GradientStop sa = stop_at(a, i);
        const GradientStop sb = stop_at(b, i);
        GradientStop& so = out.stops[i];
        so.color = lerp_color(sa.color, sb.color, t);
        so.position = lerp(sa.position, sb.position, t);
        so.has_position = true;
    }
    out.from = out.stops[0].color;
    out.to = out.stops[out.stop_count - 1].color;
    return out;
}

} // namespace

CssValue interpolate_css_value(CssProperty property, const CssValue& from, const CssValue& to,
                               float t, const CssLengthContext* context) {
    if (from.kind != to.kind) {
        // Different value types cannot interpolate; snap at the midpoint.
        return t < 0.5f ? from : to;
    }
    switch (from.kind) {
    case CssValueKind::Number: {
        CssValue out = from;
        out.number = lerp(from.number, to.number, t);
        return out;
    }
    case CssValueKind::Color: {
        CssValue out = from;
        out.color = lerp_color(from.color, to.color, t);
        return out;
    }
    case CssValueKind::Radius: {
        CssValue out = from;
        out.radius.tl = std::max(0.0f, lerp(from.radius.tl, to.radius.tl, t));
        out.radius.tr = std::max(0.0f, lerp(from.radius.tr, to.radius.tr, t));
        out.radius.br = std::max(0.0f, lerp(from.radius.br, to.radius.br, t));
        out.radius.bl = std::max(0.0f, lerp(from.radius.bl, to.radius.bl, t));
        return out;
    }
    case CssValueKind::Shadow:
        return interpolate_shadow_values(from, to, t);
    case CssValueKind::Transform: {
        CssValue out = from;
        out.transform = interpolate_transform(from.transform, to.transform, t);
        return out;
    }
    case CssValueKind::Blur: {
        CssValue out = from;
        out.blur = std::max(0.0f, lerp(from.blur, to.blur, t));
        return out;
    }
    case CssValueKind::Length:
        return interpolate_length_value(property, from, to, t, context);
    case CssValueKind::Filter: {
        CssValue out = from;
        out.filter = interpolate_filter_list(from.filter, to.filter, t);
        out.blur = filter_total_blur(out.filter);
        return out;
    }
    case CssValueKind::ClipPath: {
        CssValue out = from;
        out.clip_path = interpolate_clip_path(from.clip_path, to.clip_path, t);
        return out;
    }
    case CssValueKind::Gradient: {
        CssValue out = from;
        out.gradient = interpolate_gradient(from.gradient, to.gradient, t);
        return out;
    }
    }
    return from;
}

CssValue add_shadow_values(const CssValue& underlying, const CssValue& animated) {
    CssValue out;
    out.kind = CssValueKind::Shadow;
    const int count = std::min(kMaxShadowLayers,
                               std::max(underlying.shadows.count, animated.shadows.count));
    out.shadows.count = count;
    for (int i = 0; i < count; ++i) {
        ShadowLayer layer;
        layer.dx = 0.0f; layer.dy = 0.0f; layer.blur = 0.0f; layer.spread = 0.0f;
        layer.spread_x = 0.0f; layer.spread_y = 0.0f; layer.opacity = 1.0f;
        if (i < underlying.shadows.count) layer = underlying.shadows.layers[i];
        if (i < animated.shadows.count) {
            const ShadowLayer& b = animated.shadows.layers[i];
            layer.dx += b.dx;
            layer.dy += b.dy;
            layer.blur = std::max(0.0f, layer.blur + b.blur);
            layer.spread += b.spread;
            layer.spread_x += b.spread_x;
            layer.spread_y += b.spread_y;
            layer.intensity += b.intensity;
            layer.opacity = std::clamp(layer.opacity + b.opacity, 0.0f, 1.0f);
            layer.color = Color{clamp_channel(float(layer.color.r) + float(b.color.r)),
                                clamp_channel(float(layer.color.g) + float(b.color.g)),
                                clamp_channel(float(layer.color.b) + float(b.color.b)),
                                clamp_channel(float(layer.color.a) + float(b.color.a))};
        }
        out.shadows.layers[i] = layer;
    }
    return out;
}

CssValue add_css_value(CssProperty property, const CssValue& underlying, const CssValue& animated) {
    CssValue out = underlying;
    switch (underlying.kind) {
    case CssValueKind::Number:
        out.number = underlying.number + animated.number;
        if (property == CssProperty::Opacity) {
            out.number = std::clamp(out.number, 0.0f, 1.0f);
        }
        return out;
    case CssValueKind::Color:
        out.color = Color{clamp_channel(float(underlying.color.r) + float(animated.color.r)),
                          clamp_channel(float(underlying.color.g) + float(animated.color.g)),
                          clamp_channel(float(underlying.color.b) + float(animated.color.b)),
                          clamp_channel(float(underlying.color.a) + float(animated.color.a))};
        return out;
    case CssValueKind::Radius:
        out.radius.tl = std::max(0.0f, underlying.radius.tl + animated.radius.tl);
        out.radius.tr = std::max(0.0f, underlying.radius.tr + animated.radius.tr);
        out.radius.br = std::max(0.0f, underlying.radius.br + animated.radius.br);
        out.radius.bl = std::max(0.0f, underlying.radius.bl + animated.radius.bl);
        return out;
    case CssValueKind::Shadow:
        return add_shadow_values(underlying, animated);
    case CssValueKind::Transform:
        out.transform = add_transforms(underlying.transform, animated.transform);
        return out;
    case CssValueKind::Blur:
        out.blur = std::max(0.0f, underlying.blur + animated.blur);
        return out;
    case CssValueKind::Length: {
        if (underlying.length.unit == animated.length.unit &&
            underlying.length.unit != CssLength::Unit::Auto) {
            out.length.value = underlying.length.value + animated.length.value;
        } else if (underlying.length.unit == CssLength::Unit::Px &&
                   animated.length.unit == CssLength::Unit::Px) {
            out.length.value = underlying.length.value + animated.length.value;
        }
        return out;
    }
    case CssValueKind::Filter: {
        out.filter = animated.filter;
        out.blur = filter_total_blur(out.filter);
        return out;
    }
    case CssValueKind::ClipPath:
    case CssValueKind::Gradient:
        return animated;
    }
    return out;
}

CssValue accumulate_css_value(CssProperty property, const CssValue& underlying,
                              const CssValue& animated) {
    if (underlying.kind == CssValueKind::Transform) {
        CssValue out = underlying;
        out.transform = add_transforms(underlying.transform, animated.transform);
        return out;
    }
    return add_css_value(property, underlying, animated);
}

namespace {

CssValue make_length_px_kw(float v, bool is_auto) {
    CssValue out;
    out.kind = CssValueKind::Length;
    out.length = CssLength{is_auto ? 0.0f : v,
                           is_auto ? CssLength::Unit::Auto : CssLength::Unit::Px};
    return out;
}

CssValue make_length_from_style(bamboo::Length l) {
    CssValue out;
    out.kind = CssValueKind::Length;
    CssLength::Unit unit = CssLength::Unit::Auto;
    if (l.unit == bamboo::Length::Unit::Px) unit = CssLength::Unit::Px;
    else if (l.unit == bamboo::Length::Unit::Percent) unit = CssLength::Unit::Percent;
    out.length = CssLength{l.value, unit};
    return out;
}

float resolve_side_length(const CssLength& l, float base, bool* is_auto) {
    *is_auto = l.unit == CssLength::Unit::Auto;
    if (*is_auto) return kAuto;
    if (l.unit == CssLength::Unit::Percent) return l.value * 0.01f * base;
    return l.value;
}

} // namespace

bool transform_is_simple_2d(const TransformValue& value) {
    for (const TransformOp& op : value.ops) {
        switch (op.kind) {
        case TransformOp::Kind::Translate:
        case TransformOp::Kind::Scale:
        case TransformOp::Kind::Rotate:
        case TransformOp::Kind::RotateZ:
        case TransformOp::Kind::Skew:
        case TransformOp::Kind::Matrix:
            break;
        default:
            return false;
        }
    }
    return true;
}

void write_style_transform_2d(Style& style, const Transform2D& t) {
    style.anim_offset_x = t.tx_px;
    style.anim_offset_y = t.ty_px;
    style.anim_translate_pct_x = t.tx_pct;
    style.anim_translate_pct_y = t.ty_pct;
    style.anim_scale = 1.0f;
    style.anim_scale_x = t.scale_x;
    style.anim_scale_y = t.scale_y;
    style.anim_scale_z = t.scale_z;
    style.anim_translate_z = t.translate_z;
    style.anim_rotate_deg = t.rotate_deg;
    style.anim_rotate_x_deg = t.rotate_x_deg;
    style.anim_rotate_y_deg = t.rotate_y_deg;
    style.anim_skew_x_deg = t.skew_x_deg;
    style.anim_skew_y_deg = t.skew_y_deg;
    style.anim_perspective_px = t.perspective_px;
    style.transform_matrix_valid = false;
}

Transform2D style_transform_2d(const Style& style) {
    Transform2D t;
    t.tx_px = style.anim_offset_x;
    t.ty_px = style.anim_offset_y;
    t.tx_pct = style.anim_translate_pct_x;
    t.ty_pct = style.anim_translate_pct_y;
    t.scale_x = style.anim_scale * style.anim_scale_x;
    t.scale_y = style.anim_scale * style.anim_scale_y;
    t.scale_z = style.anim_scale_z;
    t.translate_z = style.anim_translate_z;
    t.rotate_deg = style.anim_rotate_deg;
    t.rotate_x_deg = style.anim_rotate_x_deg;
    t.rotate_y_deg = style.anim_rotate_y_deg;
    t.skew_x_deg = style.anim_skew_x_deg;
    t.skew_y_deg = style.anim_skew_y_deg;
    t.perspective_px = style.anim_perspective_px;
    return t;
}

bool style_transform_is_plain_2d(const Style& style) {
    return !style.transform_matrix_valid &&
           style.anim_scale_z == 1.0f && style.anim_translate_z == 0.0f &&
           style.anim_rotate_x_deg == 0.0f && style.anim_rotate_y_deg == 0.0f &&
           style.anim_perspective_px == 0.0f;
}

void add_style_transform_2d(Style& style, const Transform2D& a) {
    Transform2D out = style_transform_2d(style);
    out.tx_px += a.tx_px;
    out.ty_px += a.ty_px;
    out.tx_pct += a.tx_pct;
    out.ty_pct += a.ty_pct;
    out.translate_z += a.translate_z;
    out.scale_x *= a.scale_x;
    out.scale_y *= a.scale_y;
    out.scale_z *= a.scale_z;
    out.rotate_deg += a.rotate_deg;
    out.rotate_x_deg += a.rotate_x_deg;
    out.rotate_y_deg += a.rotate_y_deg;
    out.skew_x_deg += a.skew_x_deg;
    out.skew_y_deg = 0.0f;
    out.perspective_px = a.perspective_px > 0.0f ? a.perspective_px : out.perspective_px;
    write_style_transform_2d(style, out);
}

bool try_interpolate_transform_2d(const TransformValue& a, const TransformValue& b, float t,
                                  Transform2D* result) {
    if (!transform_is_simple_2d(a) || !transform_is_simple_2d(b)) return false;
    bool compatible = a.ops.size() == b.ops.size();
    if (compatible) {
        for (size_t i = 0; i < a.ops.size(); ++i) {
            if (a.ops[i].kind != b.ops[i].kind ||
                (a.ops[i].kind == TransformOp::Kind::Translate &&
                 (a.ops[i].x_percent != b.ops[i].x_percent ||
                  a.ops[i].y_percent != b.ops[i].y_percent))) {
                compatible = false;
                break;
            }
        }
    }
    if (compatible) {
        if (a.ops.size() > 16) return false;
        TransformOp ops[16]{};
        for (size_t i = 0; i < a.ops.size(); ++i) {
            const TransformOp& x = a.ops[i];
            const TransformOp& y = b.ops[i];
            TransformOp op = x;
            switch (x.kind) {
            case TransformOp::Kind::Translate:
            case TransformOp::Kind::Scale:
            case TransformOp::Kind::Skew:
                op.x = lerp(x.x, y.x, t);
                op.y = lerp(x.y, y.y, t);
                break;
            case TransformOp::Kind::Rotate:
            case TransformOp::Kind::RotateZ:
                op.x = lerp(x.x, y.x, t);
                break;
            case TransformOp::Kind::Matrix:
                op.a = lerp(x.a, y.a, t);
                op.b = lerp(x.b, y.b, t);
                op.c = lerp(x.c, y.c, t);
                op.d = lerp(x.d, y.d, t);
                op.e = lerp(x.e, y.e, t);
                op.f = lerp(x.f, y.f, t);
                break;
            default:
                return false;
            }
            ops[i] = op;
        }
        *result = resolve_transform_ops(ops, a.ops.size());
        return true;
    }
    const Transform2D x = resolve_transform(a);
    const Transform2D y = resolve_transform(b);
    Transform2D out;
    out.tx_px = lerp(x.tx_px, y.tx_px, t);
    out.ty_px = lerp(x.ty_px, y.ty_px, t);
    out.tx_pct = lerp(x.tx_pct, y.tx_pct, t);
    out.ty_pct = lerp(x.ty_pct, y.ty_pct, t);
    out.translate_z = lerp(x.translate_z, y.translate_z, t);
    out.scale_x = lerp(x.scale_x, y.scale_x, t);
    out.scale_y = lerp(x.scale_y, y.scale_y, t);
    out.scale_z = lerp(x.scale_z, y.scale_z, t);
    out.rotate_x_deg = lerp(x.rotate_x_deg, y.rotate_x_deg, t);
    out.rotate_y_deg = lerp(x.rotate_y_deg, y.rotate_y_deg, t);
    out.perspective_px = lerp(x.perspective_px, y.perspective_px, t);
    float angle_delta = y.rotate_deg - x.rotate_deg;
    while (angle_delta > 180.0f) angle_delta -= 360.0f;
    while (angle_delta < -180.0f) angle_delta += 360.0f;
    out.rotate_deg = x.rotate_deg + angle_delta * t;
    out.skew_x_deg = lerp(x.skew_x_deg, y.skew_x_deg, t);
    out.skew_y_deg = lerp(x.skew_y_deg, y.skew_y_deg, t);
    *result = out;
    return true;
}

CssValue read_css_property(const Style& style, CssProperty property) {
    CssValue out;
    switch (property) {
    case CssProperty::OffsetX:
        out.kind = CssValueKind::Number;
        out.number = style.anim_offset_x;
        break;
    case CssProperty::OffsetY:
        out.kind = CssValueKind::Number;
        out.number = style.anim_offset_y;
        break;
    case CssProperty::Scale:
        out.kind = CssValueKind::Number;
        out.number = style.anim_scale;
        break;
    case CssProperty::Opacity:
        out.kind = CssValueKind::Number;
        out.number = style.opacity;
        break;
    case CssProperty::T:
        out.kind = CssValueKind::Number;
        out.number = 0.0f;
        break;
    case CssProperty::Transform: {
        out.kind = CssValueKind::Transform;
        Transform2D t;
        t.tx_px = style.anim_offset_x;
        t.ty_px = style.anim_offset_y;
        t.tx_pct = style.anim_translate_pct_x;
        t.ty_pct = style.anim_translate_pct_y;
        t.scale_x = style.anim_scale * style.anim_scale_x;
        t.scale_y = style.anim_scale * style.anim_scale_y;
        t.scale_z = style.anim_scale_z;
        t.translate_z = style.anim_translate_z;
        t.rotate_deg = style.anim_rotate_deg;
        t.rotate_x_deg = style.anim_rotate_x_deg;
        t.rotate_y_deg = style.anim_rotate_y_deg;
        t.skew_x_deg = style.anim_skew_x_deg;
        t.skew_y_deg = style.anim_skew_y_deg;
        t.perspective_px = style.anim_perspective_px;
        out.transform = transform_value_from_2d(t);
        break;
    }
    case CssProperty::BackgroundColor:
        out.kind = CssValueKind::Color;
        out.color = style.bg;
        break;
    case CssProperty::Color:
        out.kind = CssValueKind::Color;
        out.color = style.text_color;
        break;
    case CssProperty::BorderColor:
        out.kind = CssValueKind::Color;
        out.color = style.border_color;
        break;
    case CssProperty::BorderRadius:
        out.kind = CssValueKind::Radius;
        out.radius = style.radius;
        break;
    case CssProperty::BoxShadow:
        out.kind = CssValueKind::Shadow;
        out.shadows = style.shadows;
        break;
    case CssProperty::Filter: {
        out.kind = CssValueKind::Filter;
        if (!style.filter.empty()) {
            out.filter = style.filter;
        } else if (style.effect.kind == EffectKind::Blur && style.effect.blur > 0.0f) {
            out.filter.count = 1;
            out.filter.ops[0].kind = FilterKind::Blur;
            out.filter.ops[0].amount = style.effect.blur;
        }
        out.blur = filter_total_blur(out.filter);
        break;
    }
    case CssProperty::BackdropFilter: {
        out.kind = CssValueKind::Filter;
        if (!style.backdrop_filter.empty()) {
            out.filter = style.backdrop_filter;
        } else if (style.effect.kind == EffectKind::Blur && style.effect.blur > 0.0f) {
            out.filter.count = 1;
            out.filter.ops[0].kind = FilterKind::Blur;
            out.filter.ops[0].amount = style.effect.blur;
        }
        out.blur = filter_total_blur(out.filter);
        break;
    }
    case CssProperty::BackgroundImage:
        out.kind = CssValueKind::Gradient;
        out.gradient = style.gradient;
        break;
    case CssProperty::ClipPath:
        out.kind = CssValueKind::ClipPath;
        out.clip_path = style.clip_path;
        break;
    case CssProperty::Width: return make_length_from_style(style.width);
    case CssProperty::Height: return make_length_from_style(style.height);
    case CssProperty::MinWidth: return make_length_from_style(style.min_w);
    case CssProperty::MinHeight: return make_length_from_style(style.min_h);
    case CssProperty::MaxWidth: return make_length_from_style(style.max_w);
    case CssProperty::MaxHeight: return make_length_from_style(style.max_h);
    case CssProperty::FlexBasis: return make_length_from_style(style.flex_basis);
    case CssProperty::PaddingTop: return make_length_px_kw(style.padding.top, false);
    case CssProperty::PaddingRight: return make_length_px_kw(style.padding.right, false);
    case CssProperty::PaddingBottom: return make_length_px_kw(style.padding.bottom, false);
    case CssProperty::PaddingLeft: return make_length_px_kw(style.padding.left, false);
    case CssProperty::MarginTop: return make_length_px_kw(style.margin.top, style.margin.top == kAuto);
    case CssProperty::MarginRight: return make_length_px_kw(style.margin.right, style.margin.right == kAuto);
    case CssProperty::MarginBottom: return make_length_px_kw(style.margin.bottom, style.margin.bottom == kAuto);
    case CssProperty::MarginLeft: return make_length_px_kw(style.margin.left, style.margin.left == kAuto);
    case CssProperty::Top: return make_length_px_kw(style.top, style.top == kAuto);
    case CssProperty::Right: return make_length_px_kw(style.right, style.right == kAuto);
    case CssProperty::Bottom: return make_length_px_kw(style.bottom, style.bottom == kAuto);
    case CssProperty::Left: return make_length_px_kw(style.left, style.left == kAuto);
    case CssProperty::Gap:
        out.kind = CssValueKind::Length;
        out.length = CssLength{style.gap, CssLength::Unit::Px};
        break;
    case CssProperty::RowGap:
        out.kind = CssValueKind::Length;
        out.length = CssLength{style.row_gap >= 0.0f ? style.row_gap : style.gap,
                               CssLength::Unit::Px};
        break;
    case CssProperty::ColumnGap:
        out.kind = CssValueKind::Length;
        out.length = CssLength{style.column_gap >= 0.0f ? style.column_gap : style.gap,
                               CssLength::Unit::Px};
        break;
    case CssProperty::FlexGrow:
        out.kind = CssValueKind::Number;
        out.number = style.grow;
        break;
    case CssProperty::FlexShrink:
        out.kind = CssValueKind::Number;
        out.number = style.shrink;
        break;
    case CssProperty::FontSize:
        out.kind = CssValueKind::Length;
        out.length = CssLength{style.font_size, CssLength::Unit::Px};
        break;
    case CssProperty::BorderWidth:
        out.kind = CssValueKind::Length;
        out.length = CssLength{style.border_width, CssLength::Unit::Px};
        break;
    }
    return out;
}

void write_css_property(Style& style, CssProperty property, const CssValue& value,
                        float base_w, float base_h) {
    switch (property) {
    case CssProperty::OffsetX:
        style.anim_offset_x = value.number;
        break;
    case CssProperty::OffsetY:
        style.anim_offset_y = value.number;
        break;
    case CssProperty::Scale:
        style.anim_scale = value.number;
        break;
    case CssProperty::Opacity:
        style.opacity = std::clamp(value.number, 0.0f, 1.0f);
        break;
    case CssProperty::T:
        break;
    case CssProperty::Transform: {
        const Transform2D t = resolve_transform(value.transform);
        style.anim_offset_x = t.tx_px;
        style.anim_offset_y = t.ty_px;
        style.anim_translate_pct_x = t.tx_pct;
        style.anim_translate_pct_y = t.ty_pct;
        style.anim_scale = 1.0f;
        style.anim_scale_x = t.scale_x;
        style.anim_scale_y = t.scale_y;
        style.anim_scale_z = t.scale_z;
        style.anim_translate_z = t.translate_z;
        style.anim_rotate_deg = t.rotate_deg;
        style.anim_rotate_x_deg = t.rotate_x_deg;
        style.anim_rotate_y_deg = t.rotate_y_deg;
        style.anim_skew_x_deg = t.skew_x_deg;
        style.anim_skew_y_deg = t.skew_y_deg;
        style.anim_perspective_px = t.perspective_px;
        const bool needs_matrix = transform_has_3d(value.transform) &&
                                  std::fabs(t.tx_pct) < 1e-5f &&
                                  std::fabs(t.ty_pct) < 1e-5f;
        style.transform_matrix_valid = needs_matrix;
        if (needs_matrix) {
            style.transform_matrix = transform_list_matrix(value.transform, 0.0f, 0.0f);
        }
        break;
    }
    case CssProperty::BackgroundColor:
        style.bg = value.color;
        break;
    case CssProperty::Color:
        style.text_color = value.color;
        break;
    case CssProperty::BorderColor:
        style.border_color = value.color;
        break;
    case CssProperty::BorderRadius:
        style.radius = value.radius;
        break;
    case CssProperty::BoxShadow:
        style.shadows = value.shadows;
        break;
    case CssProperty::Filter:
        style.filter = value.filter;
        if (value.filter.count == 1 && value.filter.ops[0].kind == FilterKind::Blur) {
            if (value.filter.ops[0].amount > 0.0f) {
                style.effect.kind = EffectKind::Blur;
                style.effect.blur = value.filter.ops[0].amount;
            } else if (style.effect.kind == EffectKind::Blur) {
                style.effect.kind = EffectKind::None;
                style.effect.blur = 0.0f;
            }
        } else if (value.filter.empty() && style.effect.kind == EffectKind::Blur) {
            style.effect.kind = EffectKind::None;
            style.effect.blur = 0.0f;
        }
        break;
    case CssProperty::BackdropFilter:
        style.backdrop_filter = value.filter;
        if (value.filter.count == 1 && value.filter.ops[0].kind == FilterKind::Blur) {
            if (value.filter.ops[0].amount > 0.0f) {
                style.effect.kind = EffectKind::Blur;
                style.effect.blur = value.filter.ops[0].amount;
            }
        }
        break;
    case CssProperty::BackgroundImage:
        style.gradient = value.gradient;
        break;
    case CssProperty::ClipPath:
        style.clip_path = value.clip_path;
        break;
    case CssProperty::Width:
    case CssProperty::Height:
    case CssProperty::MinWidth:
    case CssProperty::MinHeight:
    case CssProperty::MaxWidth:
    case CssProperty::MaxHeight:
    case CssProperty::FlexBasis: {
        bamboo::Length* target = property == CssProperty::Width ? &style.width
                         : property == CssProperty::Height ? &style.height
                         : property == CssProperty::MinWidth ? &style.min_w
                         : property == CssProperty::MinHeight ? &style.min_h
                         : property == CssProperty::MaxWidth ? &style.max_w
                         : property == CssProperty::MaxHeight ? &style.max_h
                                                             : &style.flex_basis;
        if (value.kind != CssValueKind::Length) break;
        if (value.length.unit == CssLength::Unit::Auto) *target = bamboo::Length{};
        else if (value.length.unit == CssLength::Unit::Percent)
            *target = bamboo::Length{value.length.value, bamboo::Length::Unit::Percent};
        else *target = bamboo::Length{value.length.value, bamboo::Length::Unit::Px};
        break;
    }
    case CssProperty::PaddingTop:
    case CssProperty::PaddingRight:
    case CssProperty::PaddingBottom:
    case CssProperty::PaddingLeft: {
        const float base = (property == CssProperty::PaddingTop || property == CssProperty::PaddingBottom)
                               ? (base_h > 0.0f ? base_h : base_w)
                               : base_w;
        const float resolved = value.kind == CssValueKind::Length
                                   ? (value.length.unit == CssLength::Unit::Percent
                                          ? value.length.value * 0.01f * base
                                          : value.length.value)
                                   : 0.0f;
        float* target = property == CssProperty::PaddingTop ? &style.padding.top
                        : property == CssProperty::PaddingRight ? &style.padding.right
                        : property == CssProperty::PaddingBottom ? &style.padding.bottom
                                                                 : &style.padding.left;
        *target = resolved;
        break;
    }
    case CssProperty::MarginTop:
    case CssProperty::MarginRight:
    case CssProperty::MarginBottom:
    case CssProperty::MarginLeft: {
        const float base = (property == CssProperty::MarginTop || property == CssProperty::MarginBottom)
                               ? base_w
                               : base_w;
        bool is_auto = false;
        const float resolved = value.kind == CssValueKind::Length
                                   ? resolve_side_length(value.length, base, &is_auto)
                                   : 0.0f;
        float* target = property == CssProperty::MarginTop ? &style.margin.top
                        : property == CssProperty::MarginRight ? &style.margin.right
                        : property == CssProperty::MarginBottom ? &style.margin.bottom
                                                               : &style.margin.left;
        *target = resolved;
        break;
    }
    case CssProperty::Top:
    case CssProperty::Right:
    case CssProperty::Bottom:
    case CssProperty::Left: {
        const bool vertical = property == CssProperty::Top || property == CssProperty::Bottom;
        const float base = vertical ? base_h : base_w;
        bool is_auto = false;
        const float resolved = value.kind == CssValueKind::Length
                                   ? resolve_side_length(value.length, base, &is_auto)
                                   : kAuto;
        float* target = property == CssProperty::Top ? &style.top
                        : property == CssProperty::Right ? &style.right
                        : property == CssProperty::Bottom ? &style.bottom
                                                          : &style.left;
        *target = resolved;
        break;
    }
    case CssProperty::Gap: {
        const float v = value.kind == CssValueKind::Length
                            ? (value.length.unit == CssLength::Unit::Percent
                                   ? value.length.value * 0.01f * base_w
                                   : value.length.value)
                            : 0.0f;
        style.gap = std::max(0.0f, v);
        style.row_gap = -1.0f;
        style.column_gap = -1.0f;
        break;
    }
    case CssProperty::RowGap:
    case CssProperty::ColumnGap: {
        const float v = value.kind == CssValueKind::Length
                            ? (value.length.unit == CssLength::Unit::Percent
                                   ? value.length.value * 0.01f * base_w
                                   : value.length.value)
                            : 0.0f;
        if (property == CssProperty::RowGap) style.row_gap = std::max(0.0f, v);
        else style.column_gap = std::max(0.0f, v);
        break;
    }
    case CssProperty::FlexGrow:
        style.grow = std::max(0.0f, value.number);
        break;
    case CssProperty::FlexShrink:
        style.shrink = std::max(0.0f, value.number);
        break;
    case CssProperty::FontSize:
        if (value.kind == CssValueKind::Length) {
            const float v = value.length.unit == CssLength::Unit::Percent
                                ? value.length.value * 0.01f * (base_h > 0.0f ? base_h : base_w)
                                : value.length.value;
            style.font_size = std::max(0.0f, v);
        }
        break;
    case CssProperty::BorderWidth:
        if (value.kind == CssValueKind::Length) {
            style.border_width = std::max(0.0f, value.length.value);
        }
        break;
    }
}

std::map<CssProperty, CssValue> read_animatable_properties(const Style& style) {
    std::map<CssProperty, CssValue> out;
    for (const CssProperty property : css_animatable_properties()) {
        out[property] = read_css_property(style, property);
    }
    return out;
}

void write_animatable_properties(Style& style,
                                 const std::map<CssProperty, CssValue>& values) {
    for (const auto& [property, value] : values) {
        write_css_property(style, property, value);
    }
}

} // namespace bamboo::anim
