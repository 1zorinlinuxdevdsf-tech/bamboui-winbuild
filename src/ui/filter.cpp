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

#include <bamboo/ui/filter.hpp>

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>

namespace bamboo {
namespace {

constexpr float kPi = 3.14159265358979323846f;

std::string_view trim(std::string_view text) {
    while (!text.empty() && std::isspace(static_cast<unsigned char>(text.front())))
        text.remove_prefix(1);
    while (!text.empty() && std::isspace(static_cast<unsigned char>(text.back())))
        text.remove_suffix(1);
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

bool parse_number_or_percent(std::string_view text, float* out) {
    text = trim(text);
    if (!text.empty() && text.back() == '%') {
        float v = 0.0f;
        if (!parse_float(text.substr(0, text.size() - 1), &v)) return false;
        *out = v / 100.0f;
        return true;
    }
    return parse_float(text, out);
}

bool parse_length_px(std::string_view text, float* out) {
    text = trim(text);
    std::string low = lower(text);
    if (low.size() > 2 && low.substr(low.size() - 2) == "px") {
        return parse_float(text.substr(0, text.size() - 2), out);
    }
    if (low == "0" || low == "0.0") {
        *out = 0.0f;
        return true;
    }
    return parse_float(text, out);
}

bool parse_angle_deg(std::string_view text, float* out) {
    text = trim(text);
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

float clamp01(float v) { return std::clamp(v, 0.0f, 1.0f); }
uint8_t u8(float v) { return uint8_t(std::clamp(v, 0.0f, 255.0f) + 0.5f); }


// Minimal CSS colour parser for drop-shadow(): hex, named basics and rgb/rgba
// (the full colour parser lives in the animation value module; the UI paint
// library stays independent of it).
std::optional<Color> parse_filter_color(std::string_view text) {
    text = trim(text);
    if (text.empty()) return std::nullopt;
    const std::string low = lower(text);
    auto hex_digit = [](char c) -> int {
        if (c >= '0' && c <= '9') return c - '0';
        if (c >= 'a' && c <= 'f') return c - 'a' + 10;
        if (c >= 'A' && c <= 'F') return c - 'A' + 10;
        return -1;
    };
    if (text.front() == '#') {
        const std::string_view h = text.substr(1);
        int v[4] = {0, 0, 0, 255};
        if (h.size() == 3 || h.size() == 4) {
            for (size_t i = 0; i < h.size(); ++i) {
                const int d = hex_digit(h[i]);
                if (d < 0) return std::nullopt;
                v[i] = d * 17;
            }
            return Color{uint8_t(v[0]), uint8_t(v[1]), uint8_t(v[2]), uint8_t(v[3])};
        }
        if (h.size() == 6 || h.size() == 8) {
            for (size_t i = 0; i < h.size() / 2; ++i) {
                const int hi = hex_digit(h[i * 2]), lo = hex_digit(h[i * 2 + 1]);
                if (hi < 0 || lo < 0) return std::nullopt;
                v[i] = hi * 16 + lo;
            }
            return Color{uint8_t(v[0]), uint8_t(v[1]), uint8_t(v[2]), uint8_t(v[3])};
        }
        return std::nullopt;
    }
    if (low == "transparent") return Color{0, 0, 0, 0};
    if (low == "black") return Color{0, 0, 0, 255};
    if (low == "white") return Color{255, 255, 255, 255};
    if (low == "red") return Color{255, 0, 0, 255};
    if (low == "green") return Color{0, 128, 0, 255};
    if (low == "blue") return Color{0, 0, 255, 255};
    if (low == "gray" || low == "grey") return Color{128, 128, 128, 255};
    if (low.rfind("rgb(", 0) == 0 || low.rfind("rgba(", 0) == 0) {
        const size_t open = text.find('(');
        const size_t close = text.rfind(')');
        if (open == std::string_view::npos || close == std::string_view::npos) return std::nullopt;
        const std::string_view inner = text.substr(open + 1, close - open - 1);
        std::vector<std::string_view> parts;
        size_t start = 0;
        for (size_t i = 0; i <= inner.size(); ++i) {
            const char c = i < inner.size() ? inner[i] : ',';
            if (c == ',' || c == ' ' || c == '/' || (c == ')' && i == inner.size())) {
                if (i > start) parts.push_back(inner.substr(start, i - start));
                start = i + 1;
            }
        }
        if (parts.size() < 3) return std::nullopt;
        float ch[4] = {0, 0, 0, 255};
        for (size_t i = 0; i < parts.size() && i < 4; ++i) {
            std::string_view p = parts[i];
            bool pct = !p.empty() && p.back() == '%';
            if (pct) p.remove_suffix(1);
            float v = 0.0f;
            if (!parse_float(p, &v)) return std::nullopt;
            if (i < 3) ch[i] = pct ? v * 2.55f : v;
            else ch[3] = pct ? v * 2.55f : v * 255.0f;
        }
        return Color{uint8_t(std::clamp(ch[0], 0.0f, 255.0f)),
                     uint8_t(std::clamp(ch[1], 0.0f, 255.0f)),
                     uint8_t(std::clamp(ch[2], 0.0f, 255.0f)),
                     uint8_t(std::clamp(ch[3], 0.0f, 255.0f))};
    }
    return std::nullopt;
}

FilterOp identity_op(FilterKind kind) {
    FilterOp op;
    op.kind = kind;
    switch (kind) {
    case FilterKind::Blur: op.amount = 0.0f; break;
    case FilterKind::Brightness:
    case FilterKind::Contrast:
    case FilterKind::Saturate:
    case FilterKind::Opacity:
        op.amount = 1.0f;
        break;
    case FilterKind::Grayscale:
    case FilterKind::Sepia:
    case FilterKind::Invert:
    case FilterKind::HueRotate:
        op.amount = 0.0f;
        break;
    case FilterKind::DropShadow:
        op.color = colors::transparent;
        break;
    }
    return op;
}

} // namespace

std::optional<FilterList> parse_filter_list(std::string_view text, std::string* error,
                                            std::vector<std::string>* warnings) {
    FilterList out;
    const std::string_view source = trim(text);
    if (source.empty() || lower(source) == "none") return out;
    size_t pos = 0;
    while (pos < source.size()) {
        while (pos < source.size() && std::isspace(static_cast<unsigned char>(source[pos]))) ++pos;
        if (pos >= source.size()) break;
        const size_t open = source.find('(', pos);
        if (open == std::string_view::npos) {
            if (error) *error = "filter function is missing '('";
            return std::nullopt;
        }
        const size_t close = source.find(')', open + 1);
        if (close == std::string_view::npos) {
            if (error) *error = "filter function is missing ')'";
            return std::nullopt;
        }
        const std::string name = lower(trim(source.substr(pos, open - pos)));
        const std::string_view inner = trim(source.substr(open + 1, close - open - 1));
        if (out.count >= kMaxFilterOps) {
            if (warnings) warnings->push_back("filter: more than 7 functions truncated");
            break;
        }
        FilterOp op;
        const auto fail = [&](std::string msg) -> std::optional<FilterList> {
            if (error) *error = std::move(msg);
            return std::nullopt;
        };
        if (name == "blur") {
            float v = 0.0f;
            if (!parse_length_px(inner, &v) || v < 0.0f) return fail("blur() expects a positive px length");
            op = identity_op(FilterKind::Blur);
            op.amount = v;
        } else if (name == "brightness" || name == "contrast" || name == "saturate" ||
                   name == "opacity") {
            float v = 1.0f;
            if (!parse_number_or_percent(inner, &v) || v < 0.0f)
                return fail(name + "() expects a non-negative number or percentage");
            op = identity_op(name == "brightness" ? FilterKind::Brightness
                             : name == "contrast" ? FilterKind::Contrast
                             : name == "saturate" ? FilterKind::Saturate
                                                  : FilterKind::Opacity);
            op.amount = v;
        } else if (name == "grayscale" || name == "sepia" || name == "invert") {
            float v = 1.0f;
            if (!inner.empty() && (!parse_number_or_percent(inner, &v) || v < 0.0f))
                return fail(name + "() expects a non-negative number or percentage");
            op = identity_op(name == "grayscale" ? FilterKind::Grayscale
                             : name == "sepia" ? FilterKind::Sepia
                                               : FilterKind::Invert);
            op.amount = clamp01(v);
        } else if (name == "hue-rotate") {
            float deg = 0.0f;
            if (!parse_angle_deg(inner, &deg)) return fail("hue-rotate() expects an angle");
            op = identity_op(FilterKind::HueRotate);
            op.amount = deg;
        } else if (name == "drop-shadow") {
            op = identity_op(FilterKind::DropShadow);
            const auto tokens = split_ws(inner);
            if (tokens.size() < 2 || tokens.size() > 4)
                return fail("drop-shadow() expects dx dy [blur] [color]");
            float dx = 0.0f, dy = 0.0f, blur = 0.0f;
            if (!parse_length_px(tokens[0], &dx) || !parse_length_px(tokens[1], &dy))
                return fail("drop-shadow() offsets must be lengths");
            size_t color_index = 2;
            if (tokens.size() >= 3 && parse_length_px(tokens[2], &blur)) {
                color_index = 3;
            }
            op.dx = dx;
            op.dy = dy;
            op.blur = std::max(0.0f, blur);
            if (color_index < tokens.size()) {
                const auto c = parse_filter_color(tokens[color_index]);
                if (!c) return fail("drop-shadow() invalid color");
                op.color = *c;
            } else {
                op.color = colors::black;
            }
        } else {
            if (error) *error = "unsupported filter function '" + name + "'";
            return std::nullopt;
        }
        out.ops[out.count++] = op;
        pos = close + 1;
    }
    return out;
}

std::string filter_list_to_css(const FilterList& list) {
    if (list.empty()) return "none";
    std::string out;
    char buf[96];
    for (int i = 0; i < list.count; ++i) {
        const FilterOp& op = list.ops[i];
        if (i > 0) out += ' ';
        switch (op.kind) {
        case FilterKind::Blur:
            std::snprintf(buf, sizeof(buf), "blur(%.3gpx)", op.amount);
            break;
        case FilterKind::Brightness: std::snprintf(buf, sizeof(buf), "brightness(%.3g)", op.amount); break;
        case FilterKind::Contrast: std::snprintf(buf, sizeof(buf), "contrast(%.3g)", op.amount); break;
        case FilterKind::Saturate: std::snprintf(buf, sizeof(buf), "saturate(%.3g)", op.amount); break;
        case FilterKind::Grayscale: std::snprintf(buf, sizeof(buf), "grayscale(%.3g)", op.amount); break;
        case FilterKind::Sepia: std::snprintf(buf, sizeof(buf), "sepia(%.3g)", op.amount); break;
        case FilterKind::HueRotate: std::snprintf(buf, sizeof(buf), "hue-rotate(%.3gdeg)", op.amount); break;
        case FilterKind::Invert: std::snprintf(buf, sizeof(buf), "invert(%.3g)", op.amount); break;
        case FilterKind::Opacity: std::snprintf(buf, sizeof(buf), "opacity(%.3g)", op.amount); break;
        case FilterKind::DropShadow:
            std::snprintf(buf, sizeof(buf), "drop-shadow(%.3gpx %.3gpx %.3gpx #%02x%02x%02x%02x)",
                          op.dx, op.dy, op.blur, op.color.r, op.color.g, op.color.b, op.color.a);
            break;
        }
        out += buf;
    }
    return out;
}

FilterList interpolate_filter_list(const FilterList& from, const FilterList& to, float t) {
    FilterList out;
    const int count = std::max(from.count, to.count);
    out.count = count;
    for (int i = 0; i < count; ++i) {
        const bool has_a = i < from.count;
        const bool has_b = i < to.count;
        FilterOp a = has_a ? from.ops[i] : identity_op(to.ops[i].kind);
        FilterOp b = has_b ? to.ops[i] : identity_op(from.ops[i].kind);
        if (a.kind != b.kind) {
            // CSS filter interpolation pads the shorter list with identity
            // functions; mismatched kinds at the same slot take the target
            // once the midpoint is crossed.
            out.ops[i] = (t < 0.5f) ? a : b;
            if (t < 0.5f) out.ops[i].amount *= (1.0f - t * 2.0f);
            continue;
        }
        FilterOp r = a;
        r.amount = a.amount + (b.amount - a.amount) * t;
        if (a.kind == FilterKind::DropShadow) {
            r.dx = a.dx + (b.dx - a.dx) * t;
            r.dy = a.dy + (b.dy - a.dy) * t;
            r.blur = std::max(0.0f, a.blur + (b.blur - a.blur) * t);
            r.color = Color{u8(a.color.r + (float(b.color.r) - a.color.r) * t),
                            u8(a.color.g + (float(b.color.g) - a.color.g) * t),
                            u8(a.color.b + (float(b.color.b) - a.color.b) * t),
                            u8(a.color.a + (float(b.color.a) - a.color.a) * t)};
        }
        out.ops[i] = r;
    }
    return out;
}

bool filter_lists_equal(const FilterList& a, const FilterList& b) {
    if (a.count != b.count) return false;
    for (int i = 0; i < a.count; ++i) {
        const FilterOp& x = a.ops[i];
        const FilterOp& y = b.ops[i];
        if (x.kind != y.kind || x.amount != y.amount || x.dx != y.dx || x.dy != y.dy ||
            x.blur != y.blur || x.color.r != y.color.r || x.color.g != y.color.g ||
            x.color.b != y.color.b || x.color.a != y.color.a) {
            return false;
        }
    }
    return true;
}

Color apply_filter_color(const FilterList& list, Color in) {
    float r = float(in.r) / 255.0f;
    float g = float(in.g) / 255.0f;
    float b = float(in.b) / 255.0f;
    float a = float(in.a) / 255.0f;
    for (int i = 0; i < list.count; ++i) {
        const FilterOp& op = list.ops[i];
        switch (op.kind) {
        case FilterKind::Brightness:
            r *= op.amount; g *= op.amount; b *= op.amount;
            break;
        case FilterKind::Contrast:
            r = (r - 0.5f) * op.amount + 0.5f;
            g = (g - 0.5f) * op.amount + 0.5f;
            b = (b - 0.5f) * op.amount + 0.5f;
            break;
        case FilterKind::Saturate: {
            const float l = 0.2126f * r + 0.7152f * g + 0.0722f * b;
            r = l + (r - l) * op.amount;
            g = l + (g - l) * op.amount;
            b = l + (b - l) * op.amount;
            break;
        }
        case FilterKind::Grayscale: {
            const float l = 0.2126f * r + 0.7152f * g + 0.0722f * b;
            r = r + (l - r) * op.amount;
            g = g + (l - g) * op.amount;
            b = b + (l - b) * op.amount;
            break;
        }
        case FilterKind::Sepia: {
            const float sr = 0.393f * r + 0.769f * g + 0.189f * b;
            const float sg = 0.349f * r + 0.686f * g + 0.168f * b;
            const float sb = 0.272f * r + 0.534f * g + 0.131f * b;
            r += (sr - r) * op.amount;
            g += (sg - g) * op.amount;
            b += (sb - b) * op.amount;
            break;
        }
        case FilterKind::HueRotate: {
            const float rad = op.amount * kPi / 180.0f;
            const float cs = std::cos(rad), sn = std::sin(rad);
            const float nr = (0.213f + cs * 0.787f - sn * 0.213f) * r +
                             (0.715f - cs * 0.715f - sn * 0.715f) * g +
                             (0.072f - cs * 0.072f + sn * 0.928f) * b;
            const float ng = (0.213f - cs * 0.213f + sn * 0.143f) * r +
                             (0.715f + cs * 0.285f + sn * 0.140f) * g +
                             (0.072f - cs * 0.072f - sn * 0.283f) * b;
            const float nb = (0.213f - cs * 0.213f - sn * 0.787f) * r +
                             (0.715f - cs * 0.715f + sn * 0.715f) * g +
                             (0.072f + cs * 0.928f + sn * 0.072f) * b;
            r = nr; g = ng; b = nb;
            break;
        }
        case FilterKind::Invert:
            r = r + (1.0f - 2.0f * r) * op.amount;
            g = g + (1.0f - 2.0f * g) * op.amount;
            b = b + (1.0f - 2.0f * b) * op.amount;
            break;
        case FilterKind::Opacity:
            a *= op.amount;
            break;
        case FilterKind::Blur:
        case FilterKind::DropShadow:
            break;
        }
        r = clamp01(r); g = clamp01(g); b = clamp01(b); a = clamp01(a);
    }
    return Color{u8(r * 255.0f), u8(g * 255.0f), u8(b * 255.0f), u8(a * 255.0f)};
}

float filter_total_blur(const FilterList& list) {
    float total = 0.0f;
    for (int i = 0; i < list.count; ++i) {
        if (list.ops[i].kind == FilterKind::Blur) total += list.ops[i].amount;
    }
    return total;
}

} // namespace bamboo
