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
                op.x = lerp(x.x, y.x, t);
                op.y = lerp(x.y, y.y, t);
                break;
            case TransformOp::Kind::Scale:
                op.x = lerp(x.x, y.x, t);
                op.y = lerp(x.y, y.y, t);
                break;
            case TransformOp::Kind::Rotate:
                op.x = lerp(x.x, y.x, t);
                break;
            case TransformOp::Kind::Skew:
                op.x = lerp(x.x, y.x, t);
                op.y = lerp(x.y, y.y, t);
                break;
            case TransformOp::Kind::Matrix:
                op.a = lerp(x.a, y.a, t);
                op.b = lerp(x.b, y.b, t);
                op.c = lerp(x.c, y.c, t);
                op.d = lerp(x.d, y.d, t);
                op.e = lerp(x.e, y.e, t);
                op.f = lerp(x.f, y.f, t);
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
    out.scale_x = lerp(x.scale_x, y.scale_x, t);
    out.scale_y = lerp(x.scale_y, y.scale_y, t);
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
    // Adding transformations composes them: translation sums, scale multiplies
    // and rotation/skew add angles.
    out.scale_x *= a.scale_x;
    out.scale_y *= a.scale_y;
    out.rotate_deg += a.rotate_deg;
    out.skew_x_deg += a.skew_x_deg;
    out.skew_y_deg += a.skew_y_deg;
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

std::optional<CssValue> parse_blur(std::string_view text, std::string* error) {
    const std::string_view source = trim(text);
    const std::string low = lower(source);
    if (low == "none") {
        CssValue out;
        out.kind = CssValueKind::Blur;
        out.blur = 0.0f;
        return out;
    }
    const size_t open = low.find('(');
    if (open == std::string::npos || low.back() != ')') {
        if (error) *error = "filter/backdrop-filter expects blur(Npx)";
        return std::nullopt;
    }
    const std::string name = low.substr(0, open);
    if (name != "blur") {
        if (error) *error = "unsupported filter function '" + name + "' (only blur() is supported)";
        return std::nullopt;
    }
    const std::string_view inner = trim(source.substr(open + 1, source.size() - open - 2));
    const Length length = parse_length(inner);
    if (!length.valid || length.percent) {
        if (error) *error = "blur() expects a pixel length";
        return std::nullopt;
    }
    CssValue out;
    out.kind = CssValueKind::Blur;
    out.blur = std::max(0.0f, length.value);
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

std::optional<CssProperty> parse_css_property(std::string_view name) {
    const std::string key = lower(trim(name));
    if (key == "transform") return CssProperty::Transform;
    if (key == "opacity") return CssProperty::Opacity;
    if (key == "background-color" || key == "background") return CssProperty::BackgroundColor;
    if (key == "color") return CssProperty::Color;
    if (key == "border-color") return CssProperty::BorderColor;
    if (key == "border-radius") return CssProperty::BorderRadius;
    if (key == "box-shadow") return CssProperty::BoxShadow;
    if (key == "filter") return CssProperty::Filter;
    if (key == "backdrop-filter") return CssProperty::BackdropFilter;
    if (key == "offset_x") return CssProperty::OffsetX;
    if (key == "offset_y") return CssProperty::OffsetY;
    if (key == "scale") return CssProperty::Scale;
    if (key == "t") return CssProperty::T;
    return std::nullopt;
}

const char* css_property_name(CssProperty property) {
    switch (property) {
    case CssProperty::OffsetX: return "offset_x";
    case CssProperty::OffsetY: return "offset_y";
    case CssProperty::Scale: return "scale";
    case CssProperty::Opacity: return "opacity";
    case CssProperty::T: return "t";
    case CssProperty::Transform: return "transform";
    case CssProperty::BackgroundColor: return "background-color";
    case CssProperty::Color: return "color";
    case CssProperty::BorderColor: return "border-color";
    case CssProperty::BorderRadius: return "border-radius";
    case CssProperty::BoxShadow: return "box-shadow";
    case CssProperty::Filter: return "filter";
    case CssProperty::BackdropFilter: return "backdrop-filter";
    }
    return "unknown";
}

CssValueKind css_property_kind(CssProperty property) {
    switch (property) {
    case CssProperty::OffsetX:
    case CssProperty::OffsetY:
    case CssProperty::Scale:
    case CssProperty::Opacity:
    case CssProperty::T:
        return CssValueKind::Number;
    case CssProperty::Transform: return CssValueKind::Transform;
    case CssProperty::BackgroundColor:
    case CssProperty::Color:
    case CssProperty::BorderColor:
        return CssValueKind::Color;
    case CssProperty::BorderRadius: return CssValueKind::Radius;
    case CssProperty::BoxShadow: return CssValueKind::Shadow;
    case CssProperty::Filter:
    case CssProperty::BackdropFilter:
        return CssValueKind::Blur;
    }
    return CssValueKind::Number;
}

bool css_property_paints(CssProperty property) {
    return property != CssProperty::T;
}

bool css_property_is_transform(CssProperty property) {
    return property == CssProperty::Transform || property == CssProperty::OffsetX ||
           property == CssProperty::OffsetY || property == CssProperty::Scale;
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
        const std::vector<std::string_view> args = split_top_level(inner, ',');
        const auto fail = [&](std::string message) -> std::optional<TransformValue> {
            if (error) *error = std::move(message);
            return std::nullopt;
        };
        if (name == "translate" || name == "translatex" || name == "translatey" ||
            name == "translate3d") {
            if (args.empty() || args.size() > 3) return fail(name + "() argument count");
            Length lx{0, false, true};
            Length ly{0, false, true};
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
                if (!lx.valid || !ly.valid) return fail("translate3d() expects lengths");
                if (warnings) warnings->push_back("translate3d(): z component ignored (2D canvas)");
            }
            if (lx.percent != ly.percent) {
                if (lx.value != 0.0f) out.ops.push_back(make_translate(lx.value, 0.0f, lx.percent, false));
                if (ly.value != 0.0f) out.ops.push_back(make_translate(0.0f, ly.value, false, ly.percent));
            } else {
                out.ops.push_back(make_translate(lx.value, ly.value, lx.percent, ly.percent));
            }
        } else if (name == "scale" || name == "scalex" || name == "scaley") {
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
                if (args.size() == 2 && !parse_float(args[1], &sy)) {
                    return fail("scale() expects numbers");
                }
            }
            out.ops.push_back(make_scale(sx, sy));
        } else if (name == "rotate") {
            if (args.size() != 1) return fail("rotate() expects one angle");
            float deg = 0.0f;
            if (!parse_angle_deg(args[0], &deg)) return fail("rotate() expects an angle");
            out.ops.push_back(make_rotate(deg));
        } else if (name == "skew" || name == "skewx" || name == "skewy") {
            if (args.empty() || args.size() > 2) return fail(name + "() argument count");
            float ax = 0.0f, ay = 0.0f;
            if (name == "skewx") {
                if (!parse_angle_deg(args[0], &ax)) return fail("skewx() expects an angle");
            } else if (name == "skewy") {
                if (!parse_angle_deg(args[0], &ay)) return fail("skewy() expects an angle");
            } else {
                if (!parse_angle_deg(args[0], &ax)) return fail("skew() expects angles");
                if (args.size() == 2 && !parse_angle_deg(args[1], &ay)) {
                    return fail("skew() expects angles");
                }
            }
            out.ops.push_back(make_skew(ax, ay));
        } else if (name == "matrix") {
            std::vector<float> nums;
            if (!parse_number_list(inner, &nums) || nums.size() != 6) {
                return fail("matrix() expects six numbers");
            }
            TransformOp op;
            op.kind = TransformOp::Kind::Matrix;
            op.a = nums[0]; op.b = nums[1]; op.c = nums[2];
            op.d = nums[3]; op.e = nums[4]; op.f = nums[5];
            out.ops.push_back(op);
        } else {
            return fail("unsupported transform function '" + name + "()'");
        }
        pos = close + 1;
    }
    return out;
}

Transform2D resolve_transform(const TransformValue& value) {
    Transform2D out;
    Mat2 linear;
    float tx_px = 0.0f, ty_px = 0.0f;
    float tx_pct = 0.0f, ty_pct = 0.0f;
    float direct_rotate = 0.0f;
    bool any_rotate = false;
    for (const TransformOp& op : value.ops) {
        switch (op.kind) {
        case TransformOp::Kind::Translate: {
            if (op.x_percent) tx_pct += op.x;
            else tx_px += linear.a * op.x;
            if (op.y_percent) ty_pct += op.y;
            else ty_px += linear.d * op.y;
            break;
        }
        case TransformOp::Kind::Scale:
            linear = mul(linear, Mat2{op.x, 0.0f, 0.0f, op.y});
            break;
        case TransformOp::Kind::Rotate: {
            const float rad = op.x * kDegToRad;
            const float cs = std::cos(rad);
            const float sn = std::sin(rad);
            linear = mul(linear, Mat2{cs, sn, -sn, cs});
            direct_rotate += op.x;
            any_rotate = true;
            break;
        }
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
    return out;
}

bool transform_is_identity(const TransformValue& value) {
    const Transform2D r = resolve_transform(value);
    return std::fabs(r.tx_px) < 1e-6f && std::fabs(r.ty_px) < 1e-6f &&
           std::fabs(r.tx_pct) < 1e-6f && std::fabs(r.ty_pct) < 1e-6f &&
           std::fabs(r.scale_x - 1.0f) < 1e-6f && std::fabs(r.scale_y - 1.0f) < 1e-6f &&
           std::fabs(r.rotate_deg) < 1e-6f && std::fabs(r.skew_x_deg) < 1e-6f;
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
    if (kind == CssValueKind::Blur) return parse_blur(source, error);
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

CssValue interpolate_css_value(CssProperty property, const CssValue& from, const CssValue& to,
                               float t) {
    (void)property;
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
        t.rotate_deg = style.anim_rotate_deg;
        t.skew_x_deg = style.anim_skew_x_deg;
        t.skew_y_deg = style.anim_skew_y_deg;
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
    case CssProperty::Filter:
    case CssProperty::BackdropFilter:
        out.kind = CssValueKind::Blur;
        out.blur = style.effect.kind == EffectKind::Blur ? style.effect.blur : 0.0f;
        break;
    }
    return out;
}

void write_css_property(Style& style, CssProperty property, const CssValue& value) {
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
        style.anim_rotate_deg = t.rotate_deg;
        style.anim_skew_x_deg = t.skew_x_deg;
        style.anim_skew_y_deg = t.skew_y_deg;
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
    case CssProperty::BackdropFilter:
        if (value.blur > 0.0f) {
            style.effect.kind = EffectKind::Blur;
            style.effect.blur = value.blur;
        } else if (style.effect.kind == EffectKind::Blur) {
            style.effect.kind = EffectKind::None;
            style.effect.blur = 0.0f;
        }
        break;
    }
}

std::map<CssProperty, CssValue> read_animatable_properties(const Style& style) {
    std::map<CssProperty, CssValue> out;
    for (CssProperty property :
         {CssProperty::Transform, CssProperty::Opacity,
          CssProperty::BackgroundColor, CssProperty::Color,
          CssProperty::BorderColor, CssProperty::BorderRadius,
          CssProperty::BoxShadow, CssProperty::Filter}) {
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
