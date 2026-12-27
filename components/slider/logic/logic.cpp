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

#include <bamboo/components/slider/SliderLogic.hpp>

#include <bamboo/ui/theme.hpp>

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <string_view>

namespace bamboo::slider::logic {

namespace {

std::string_view trim(std::string_view value) {
    while (!value.empty() &&
           (value.front() == ' ' || value.front() == '\t' ||
            value.front() == '\r' || value.front() == '\n')) {
        value.remove_prefix(1);
    }
    while (!value.empty() &&
           (value.back() == ' ' || value.back() == '\t' ||
            value.back() == '\r' || value.back() == '\n')) {
        value.remove_suffix(1);
    }
    return value;
}

int hex_digit(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

float range_epsilon(const SliderProps& props) {
    return std::max(1.0f, props.max - props.min) * 1e-6f;
}

float resolve_size(float value, float fallback) {
    return value < 0.0f ? fallback : value;
}

} // namespace

// ── Colour helpers ──────────────────────────────────────────────────────────

bool parse_hex_rgba(std::string_view text, Color& out) {
    text = trim(text);
    if (text.size() < 4 || text.front() != '#') return false;
    text.remove_prefix(1);
    if (text.size() != 3 && text.size() != 6 && text.size() != 8) return false;
    for (char c : text) {
        if (hex_digit(c) < 0) return false;
    }
    const auto byte = [&](size_t i) {
        return static_cast<uint8_t>(hex_digit(text[i]) * 16 + hex_digit(text[i + 1]));
    };
    if (text.size() == 3) {
        out = Color{static_cast<uint8_t>(hex_digit(text[0]) * 17),
                    static_cast<uint8_t>(hex_digit(text[1]) * 17),
                    static_cast<uint8_t>(hex_digit(text[2]) * 17), 255};
        return true;
    }
    out = Color{byte(0), byte(2), byte(4),
                text.size() == 8 ? byte(6) : static_cast<uint8_t>(255)};
    return true;
}

namespace {

bool resolve_optional_color(std::string_view raw, const Theme& theme, Color& out) {
    const std::string_view text = trim(raw);
    if (text.empty()) return false;
    if (text == "transparent" || text == "none") {
        out = colors::transparent;
        return true;
    }
    if (Color parsed{}; parse_hex_rgba(text, parsed)) {
        out = parsed;
        return true;
    }
    if (text == "bg") { out = theme.bg; return true; }
    if (text == "surface") { out = theme.surface; return true; }
    if (text == "surface_alt") { out = theme.surface_alt; return true; }
    if (text == "fg") { out = theme.fg; return true; }
    if (text == "fg_muted") { out = theme.fg_muted; return true; }
    if (text == "border") { out = theme.border; return true; }
    if (text == "primary") { out = theme.primary; return true; }
    if (text == "primary_fg") { out = theme.primary_fg; return true; }
    if (text == "danger") { out = theme.danger; return true; }
    if (text == "success") { out = theme.success; return true; }
    if (text == "editor_bg") { out = theme.editor_bg; return true; }
    if (text == "indent_guide") { out = theme.indent_guide; return true; }
    return false;
}

Color resolve_with_theme(std::string_view text, Color fallback, const Theme& theme) {
    Color out{};
    if (resolve_optional_color(text, theme, out)) return out;
    return fallback;
}

struct ResolvedStop {
    Color color{};
    float position = 0.0f;
};

int gather_gradient_stops(const GradientStyle& style, const Theme& theme,
                          ResolvedStop (&out)[4]) {
    ResolvedStop tmp[4]{};
    int n = 0;
    for (const GradientStopStyle& stop : style.stops) {
        if (n >= 4) break;
        Color color{};
        if (!resolve_optional_color(stop.color, theme, color)) continue;
        tmp[n].color = color;
        tmp[n].position = stop.position >= 0.0f
                              ? std::clamp(stop.position, 0.0f, 1.0f)
                              : (n == 0 ? 0.0f : -1.0f);
        ++n;
    }
    if (n < 2) return 0;
    for (int i = 0; i < n; ++i) {
        if (tmp[i].position < 0.0f) {
            tmp[i].position = static_cast<float>(i) / static_cast<float>(n - 1);
        }
    }
    for (int i = 1; i < n; ++i) {
        ResolvedStop key = tmp[i];
        int j = i - 1;
        while (j >= 0 && tmp[j].position > key.position) {
            tmp[j + 1] = tmp[j];
            --j;
        }
        tmp[j + 1] = key;
    }
    tmp[0].position = 0.0f;
    tmp[n - 1].position = 1.0f;
    for (int i = 0; i < n; ++i) out[i] = tmp[i];
    return n;
}

bool gradient_valid(const GradientStyle& style, const Theme& theme) {
    ResolvedStop stops[4]{};
    return gather_gradient_stops(style, theme, stops) >= 2;
}

bool resolve_border_gradient(const GradientStyle& style, const Theme& theme,
                             BorderGradient& out) {
    ResolvedStop stops[4]{};
    const int n = gather_gradient_stops(style, theme, stops);
    if (n < 2) return false;
    out = BorderGradient{};
    out.enabled = true;
    out.angle = style.angle;
    out.stop_count = n;
    for (int i = 0; i < n; ++i) {
        out.stops[i] = BorderGradientStop{stops[i].position, stops[i].color};
    }
    return true;
}

bool resolve_background_gradient(const GradientStyle& style, const Theme& theme,
                                 Gradient& out) {
    ResolvedStop stops[4]{};
    const int n = gather_gradient_stops(style, theme, stops);
    if (n < 2) return false;
    out = Gradient{};
    out.enabled = true;
    out.kind = GradientKind::Linear;
    out.angle = style.angle;
    out.stop_count = n;
    for (int i = 0; i < n; ++i) {
        out.stops[i].color = stops[i].color;
        out.stops[i].position = stops[i].position;
        out.stops[i].has_position = true;
    }
    out.from = stops[0].color;
    out.to = stops[n - 1].color;
    return true;
}

ShadowStack shadow_preset_stack(ShadowPreset preset, const Theme& theme) {
    ShadowStack stack{};
    if (preset == ShadowPreset::Sm) {
        stack.layers[0] = ShadowLayer{0.0f, theme.shadow_dy_sm, theme.shadow_blur_sm, 0.0f,
                                      colors::transparent};
        stack.count = 1;
    } else if (preset == ShadowPreset::Md) {
        stack.layers[0] = ShadowLayer{0.0f, theme.shadow_dy_md, theme.shadow_blur_md, 0.0f,
                                      colors::transparent};
        stack.count = 1;
    } else if (preset == ShadowPreset::Lg) {
        stack.layers[0] = ShadowLayer{0.0f, theme.shadow_dy_lg, theme.shadow_blur_lg, 0.0f,
                                      colors::transparent};
        stack.count = 1;
    }
    return stack;
}

void clear_shadow_stack(ShadowStack& stack) { stack.count = 0; }

void apply_shadow_override(const PartPaint& p, const Theme& theme, ResolvedPaint& out) {
    if (p.shadow_layers.has_value()) {
        out.has_shadow = true;
        clear_shadow_stack(out.shadows);
        const int count = std::min<int>(static_cast<int>(p.shadow_layers->size()),
                                        kMaxShadowLayers);
        out.shadows.count = std::max(0, count);
        for (int i = 0; i < out.shadows.count; ++i) {
            out.shadows.layers[i] = (*p.shadow_layers)[static_cast<size_t>(i)];
        }
    } else if (p.shadow.has_value()) {
        out.has_shadow = true;
        clear_shadow_stack(out.shadows);
        out.shadows.layers[0] = *p.shadow;
        out.shadows.count = 1;
    } else if (p.shadow_preset != ShadowPreset::Inherit) {
        out.has_shadow = true;
        if (p.shadow_preset == ShadowPreset::Off) {
            clear_shadow_stack(out.shadows);
        } else {
            out.shadows = shadow_preset_stack(p.shadow_preset, theme);
        }
    }
}

Radius4 radius4_of(float r) { return Radius4{r, r, r, r}; }

void apply_corners(Radius4& radius, const CornerRadii& corners) {
    if (corners.tl >= 0.0f) radius.tl = corners.tl;
    if (corners.tr >= 0.0f) radius.tr = corners.tr;
    if (corners.br >= 0.0f) radius.br = corners.br;
    if (corners.bl >= 0.0f) radius.bl = corners.bl;
}

ResolvedPaint resolve_base_paint(const PartPaint& p, const Theme& theme, Color default_bg,
                                 Color default_border, bool has_default_text,
                                 Color default_text, float default_border_width,
                                 Radius4 default_radius) {
    ResolvedPaint out;
    out.has_background = true;
    out.background = default_bg;
    out.has_border_color = true;
    out.border_color = default_border;
    out.has_border_width = true;
    out.border_width = std::max(0.0f, default_border_width);
    out.has_radius = true;
    out.radius = default_radius;
    if (has_default_text) {
        out.has_text_color = true;
        out.text_color = default_text;
    }

    if (!p.background.empty()) {
        out.background = resolve_with_theme(p.background, out.background, theme);
    }
    if (!p.border_color.empty()) {
        out.border_color = resolve_with_theme(p.border_color, out.border_color, theme);
    }
    if (!p.text_color.empty()) {
        out.has_text_color = true;
        out.text_color =
            resolve_with_theme(p.text_color, has_default_text ? default_text : theme.fg, theme);
    }
    if (p.border_width >= 0.0f) out.border_width = p.border_width;
    if (p.radius >= 0.0f) out.radius = radius4_of(p.radius);
    apply_corners(out.radius, p.corners);
    apply_shadow_override(p, theme, out);
    if (resolve_border_gradient(p.border_gradient, theme, out.border_gradient)) {
        out.has_border_gradient = true;
    }
    if (resolve_background_gradient(p.background_gradient, theme, out.background_gradient)) {
        out.has_background_gradient = true;
    }
    if (p.beam.has_value()) {
        out.has_beam = true;
        out.beam = *p.beam;
    }
    if (p.opacity.has_value()) {
        out.has_opacity = true;
        out.opacity = std::clamp(*p.opacity, 0.0f, 1.0f);
    }
    if (p.clip_path.has_value()) {
        out.has_clip_path = true;
        out.clip_path = *p.clip_path;
    }
    return out;
}

ResolvedPaint resolve_state_paint(const PartPaint& p, const Theme& theme) {
    ResolvedPaint out;
    Color color{};
    if (resolve_optional_color(p.background, theme, color)) {
        out.has_background = true;
        out.background = color;
    }
    if (resolve_optional_color(p.border_color, theme, color)) {
        out.has_border_color = true;
        out.border_color = color;
    }
    if (resolve_optional_color(p.text_color, theme, color)) {
        out.has_text_color = true;
        out.text_color = color;
    }
    if (p.border_width >= 0.0f) {
        out.has_border_width = true;
        out.border_width = p.border_width;
    }
    if (p.radius >= 0.0f || p.corners.tl >= 0.0f || p.corners.tr >= 0.0f ||
        p.corners.br >= 0.0f || p.corners.bl >= 0.0f) {
        out.has_radius = true;
        out.radius = p.radius >= 0.0f ? radius4_of(p.radius) : Radius4{};
        // Corners are relative to the inherited base radius; store them in a
        // synthetic radius only for explicit corners (overlay handles <0).
        out.radius = Radius4{p.corners.tl >= 0.0f ? p.corners.tl : (p.radius >= 0.0f ? p.radius : -1.0f),
                             p.corners.tr >= 0.0f ? p.corners.tr : (p.radius >= 0.0f ? p.radius : -1.0f),
                             p.corners.br >= 0.0f ? p.corners.br : (p.radius >= 0.0f ? p.radius : -1.0f),
                             p.corners.bl >= 0.0f ? p.corners.bl : (p.radius >= 0.0f ? p.radius : -1.0f)};
    }
    apply_shadow_override(p, theme, out);
    if (resolve_border_gradient(p.border_gradient, theme, out.border_gradient)) {
        out.has_border_gradient = true;
    }
    if (resolve_background_gradient(p.background_gradient, theme, out.background_gradient)) {
        out.has_background_gradient = true;
    }
    if (p.beam.has_value()) {
        out.has_beam = true;
        out.beam = *p.beam;
    }
    if (p.opacity.has_value()) {
        out.has_opacity = true;
        out.opacity = std::clamp(*p.opacity, 0.0f, 1.0f);
    }
    if (p.clip_path.has_value()) {
        out.has_clip_path = true;
        out.clip_path = *p.clip_path;
    }
    return out;
}

void resolve_all_states(const PartStyle& p, const Theme& theme, ResolvedPartStyle& out) {
    out.hover = resolve_state_paint(p.hover, theme);
    out.press = resolve_state_paint(p.press, theme);
    out.disabled = resolve_state_paint(p.disabled, theme);
    out.focus = resolve_state_paint(p.focus, theme);
}

} // namespace

// ── Values / range / formatting ─────────────────────────────────────────────

SliderProps resolve(SliderProps props) {
    if (!std::isfinite(props.min)) props.min = 0.0f;
    if (!std::isfinite(props.max)) props.max = 100.0f;
    if (props.max < props.min) std::swap(props.min, props.max);
    if (props.max == props.min) props.max = props.min + 1.0f;
    if (!std::isfinite(props.step) || props.step < 0.0f) props.step = 0.0f;

    if (props.compact) {
        if (props.width == 240.0f) props.width = 180.0f;
        if (props.height == 28.0f) props.height = 22.0f;
        if (props.track_height == 4.0f) props.track_height = 3.0f;
        if (props.thumb_size == 16.0f) props.thumb_size = 12.0f;
    }

    if (!std::isfinite(props.width) || props.width <= 0.0f) props.width = 240.0f;
    if (!std::isfinite(props.height) || props.height <= 0.0f) props.height = 28.0f;
    if (!std::isfinite(props.track_height)) props.track_height = 4.0f;
    if (!std::isfinite(props.thumb_size)) props.thumb_size = 16.0f;
    props.width = std::max(1.0f, props.width);
    props.height = std::max(1.0f, props.height);
    const float thumb_limit = std::max(1.0f, std::min(props.width, props.height));
    props.track_height = std::clamp(props.track_height, 1.0f, thumb_limit);
    props.thumb_size = std::clamp(props.thumb_size, std::min(4.0f, thumb_limit), thumb_limit);
    if (props.radius >= 0.0f) {
        props.radius = std::clamp(props.radius, 0.0f, props.thumb_size * 0.5f);
    }

    const float range = props.max - props.min;
    if (!std::isfinite(props.min_separation) || props.min_separation < 0.0f) {
        props.min_separation = 0.0f;
    }
    props.min_separation = std::min(props.min_separation, range);

    float low = std::isfinite(props.value)
                    ? std::clamp(props.value, props.min, props.max)
                    : props.min;
    float high = std::isfinite(props.upper_value)
                     ? std::clamp(props.upper_value, props.min, props.max)
                     : low;
    if (props.range) {
        if (high < low) std::swap(low, high);
        if (high - low < props.min_separation) {
            if (low + props.min_separation <= props.max) {
                high = low + props.min_separation;
            } else {
                high = props.max;
                low = props.max - props.min_separation;
            }
        }
    }
    props.value = low;
    props.upper_value = high;
    return props;
}

float clamp_value(const SliderProps& props, float value) {
    if (!std::isfinite(value)) return props.min;
    return std::clamp(value, props.min, props.max);
}

float fraction_of(const SliderProps& props, float value) {
    const float range = props.max - props.min;
    if (!(range > 0.0f)) return 0.0f;
    return std::clamp((value - props.min) / range, 0.0f, 1.0f);
}

float fraction(const SliderProps& props) { return fraction_of(props, props.value); }

float snap_value(const SliderProps& props, float value) {
    const float clamped = clamp_value(props, value);
    if (!(props.step > 0.0f)) return clamped;
    if (clamped <= props.min) return props.min;
    if (clamped >= props.max) return props.max;
    const double low = props.min;
    const double n = std::round((double(clamped) - low) / double(props.step));
    double snapped = low + n * double(props.step);
    snapped = std::clamp(snapped, double(props.min), double(props.max));
    float out = static_cast<float>(snapped);
    if (std::fabs(out) < 1e-12f) out = 0.0f;
    return clamp_value(props, out);
}

float value_at(const SliderProps& props, float normalized_x) {
    const float t = std::clamp(normalized_x, 0.0f, 1.0f);
    if (t <= 0.0f) return props.min;
    if (t >= 1.0f) return props.max;
    const float raw = props.min + t * (props.max - props.min);
    return snap_value(props, raw);
}

float step_value(const SliderProps& props, float current, int steps) {
    const float clamped = clamp_value(props, current);
    if (!(props.step > 0.0f)) return clamped;
    const double low = props.min;
    const long long base = static_cast<long long>(
        std::llround((double(clamped) - low) / double(props.step)));
    const long long idx = base + steps;
    const double value = low + double(idx) * double(props.step);
    if (value <= double(props.min)) return props.min;
    if (value >= double(props.max)) return props.max;
    float out = static_cast<float>(value);
    if (std::fabs(out) < 1e-12f) out = 0.0f;
    return clamp_value(props, out);
}

float visual_fraction(const SliderProps& props, float value) {
    const float f = fraction_of(props, value);
    const bool vertical = props.orientation == SliderOrientation::Vertical;
    const bool horiz_flip = props.inverted != props.rtl;
    float p = 0.0f; // travel fraction from left/top
    if (vertical) {
        p = props.inverted ? f : 1.0f - f;
    } else {
        p = horiz_flip ? 1.0f - f : f;
    }
    const float size = std::max(1.0f, vertical ? props.height : props.width);
    const float inset = std::min(props.thumb_size * 0.5f, size * 0.5f);
    const float travel = std::max(0.0f, size - 2.0f * inset);
    return std::clamp((inset + p * travel) / size, 0.0f, 1.0f);
}

float pointer_fraction(const SliderProps& props, float normalized_input) {
    const bool vertical = props.orientation == SliderOrientation::Vertical;
    const float norm = std::clamp(normalized_input, 0.0f, 1.0f);
    const float raw_axis = vertical ? 1.0f - norm : norm; // from left/top
    const float size = std::max(1.0f, vertical ? props.height : props.width);
    const float inset = std::min(props.thumb_size * 0.5f, size * 0.5f);
    const float travel = std::max(0.0f, size - 2.0f * inset);
    float t = 0.0f;
    if (travel > 0.0f) {
        t = std::clamp((raw_axis * size - inset) / travel, 0.0f, 1.0f);
    }
    const bool horiz_flip = props.inverted != props.rtl;
    const float f = vertical ? (props.inverted ? t : 1.0f - t)
                             : (horiz_flip ? 1.0f - t : t);
    return std::clamp(f, 0.0f, 1.0f);
}

float pointer_value(const SliderProps& props, float normalized_input) {
    const float f = pointer_fraction(props, normalized_input);
    return snap_value(props, props.min + f * (props.max - props.min));
}

SliderRange normalize_range(const SliderProps& props, float lower, float upper) {
    const float range = props.max - props.min;
    const float sep = std::clamp(props.min_separation, 0.0f, range);
    float low = clamp_value(props, lower);
    float high = clamp_value(props, upper);
    if (high < low) std::swap(low, high);
    if (high - low < sep) {
        if (low + sep <= props.max) {
            high = low + sep;
        } else {
            high = props.max;
            low = props.max - sep;
        }
    }
    return SliderRange{low, high};
}

SliderRange range_of(const SliderProps& props) {
    if (props.range) return normalize_range(props, props.value, props.upper_value);
    return SliderRange{clamp_value(props, props.value), clamp_value(props, props.upper_value)};
}

SliderRange set_range_lower(const SliderProps& props, SliderRange current,
                            float requested) {
    SliderRange cur = normalize_range(props, current.lower, current.upper);
    const float range = props.max - props.min;
    const float eps = range_epsilon(props);
    const float sep = std::clamp(props.min_separation, 0.0f, range);
    const float upper = cur.upper;
    const float limit = upper - sep;
    float next = snap_value(props, std::isfinite(requested) ? requested : cur.lower);
    if (next > limit + eps) {
        if (props.step > 0.0f) {
            double idx = std::floor((double(limit) - double(props.min)) /
                                    double(props.step) + 1e-6);
            double val = double(props.min) + idx * double(props.step);
            if (val > double(limit) + 1e-6) val -= double(props.step);
            next = static_cast<float>(val);
        }
        if (next > limit) next = limit;
    }
    next = clamp_value(props, next);
    if (upper - next < sep - eps) next = std::max(props.min, upper - sep);
    if (upper - next < sep - eps) next = std::min(upper, props.max);
    return SliderRange{clamp_value(props, next), upper};
}

SliderRange set_range_upper(const SliderProps& props, SliderRange current,
                            float requested) {
    SliderRange cur = normalize_range(props, current.lower, current.upper);
    const float range = props.max - props.min;
    const float eps = range_epsilon(props);
    const float sep = std::clamp(props.min_separation, 0.0f, range);
    const float lower = cur.lower;
    const float limit = lower + sep;
    float next = snap_value(props, std::isfinite(requested) ? requested : cur.upper);
    if (next < limit - eps) {
        if (props.step > 0.0f) {
            double idx = std::ceil((double(limit) - double(props.min)) /
                                       double(props.step) - 1e-6);
            double val = double(props.min) + idx * double(props.step);
            if (val < double(limit) - 1e-6) val += double(props.step);
            next = static_cast<float>(val);
        }
        if (next < limit) next = limit;
    }
    next = clamp_value(props, next);
    if (next - lower < sep - eps) next = std::min(props.max, lower + sep);
    if (next - lower < sep - eps) next = std::max(lower, props.min);
    return SliderRange{lower, clamp_value(props, next)};
}

float reset_value(const SliderProps& props) {
    if (props.reset_value.has_value()) return clamp_value(props, *props.reset_value);
    const float mid = props.min + (props.max - props.min) * 0.5f;
    return snap_value(props, mid);
}

SliderRange reset_range(const SliderProps& props) {
    float low = props.reset_value.has_value() ? clamp_value(props, *props.reset_value)
                                              : props.min;
    float high = props.reset_upper_value.has_value()
                     ? clamp_value(props, *props.reset_upper_value)
                     : props.max;
    return normalize_range(props, low, high);
}

int value_decimals(const SliderProps& props) {
    if (props.decimals >= 0) return std::clamp(props.decimals, 0, 9);
    if (props.step > 0.0f && std::isfinite(props.step)) {
        double step = props.step;
        for (int d = 0; d <= 6; ++d) {
            const double scaled = step * std::pow(10.0, d);
            if (std::fabs(scaled - std::round(scaled)) < 1e-4) return d;
        }
        return 6;
    }
    return 2;
}

std::string format_value(const SliderProps& props, float value) {
    std::string core;
    if (props.format_value) {
        core = props.format_value(value);
    } else if (!props.value_format.empty()) {
        char buf[128];
        const int n = std::snprintf(buf, sizeof(buf), props.value_format.c_str(),
                                    static_cast<double>(value));
        if (n > 0) core.assign(buf, static_cast<size_t>(std::min(n, 127)));
        else core = std::to_string(value);
    } else {
        const int decimals = value_decimals(props);
        char buf[128];
        std::snprintf(buf, sizeof(buf), "%.*f", decimals, static_cast<double>(value));
        core = buf;
        if (props.decimals < 0 && core.find('.') != std::string::npos) {
            while (!core.empty() && core.back() == '0') core.pop_back();
            if (!core.empty() && core.back() == '.') core.pop_back();
        }
    }
    if (core == "-0") core = "0";
    return props.prefix + core + props.suffix;
}

std::string format_tick_label(const SliderProps& props, const SliderTick& tick) {
    if (!tick.label.empty()) return tick.label;
    return format_value(props, tick.value);
}

std::vector<SliderTick> parse_ticks_csv(std::string_view csv) {
    std::vector<SliderTick> out;
    size_t start = 0;
    while (start <= csv.size()) {
        const size_t comma = csv.find(',', start);
        const std::string_view part =
            comma == std::string_view::npos ? csv.substr(start)
                                            : csv.substr(start, comma - start);
        std::string_view token = trim(part);
        if (!token.empty()) {
            std::string_view value_text = token;
            std::string_view label_text;
            const size_t sep = token.find_first_of(":=");
            if (sep != std::string_view::npos) {
                value_text = trim(token.substr(0, sep));
                label_text = trim(token.substr(sep + 1));
            }
            if (!value_text.empty()) {
                const std::string value_str(value_text);
                char* end = nullptr;
                const float value = std::strtof(value_str.c_str(), &end);
                if (end != value_str.c_str() && end && *end == '\0' &&
                    std::isfinite(value)) {
                    SliderTick tick;
                    tick.value = value;
                    if (!label_text.empty()) tick.label = std::string(label_text);
                    out.push_back(std::move(tick));
                }
            }
        }
        if (comma == std::string_view::npos) break;
        start = comma + 1;
    }
    return out;
}

std::vector<SliderTick> resolve_ticks(const SliderProps& props) {
    std::vector<SliderTick> out;
    if (!props.ticks.empty()) {
        out = props.ticks;
        for (SliderTick& tick : out) tick.value = clamp_value(props, tick.value);
        return out;
    }
    if (!props.show_ticks) return out;
    int count = props.tick_count > 0 ? props.tick_count : 5;
    if (count < 2) count = 2;
    const float range = props.max - props.min;
    out.reserve(static_cast<size_t>(count));
    for (int i = 0; i < count; ++i) {
        const float t = static_cast<float>(i) / static_cast<float>(count - 1);
        out.push_back(SliderTick{props.min + range * t});
    }
    return out;
}

// ── Colour resolution ───────────────────────────────────────────────────────

Color resolve_color(std::string_view text, Color fallback, const Theme& theme) {
    return resolve_with_theme(text, fallback, theme);
}

Color resolve_color(std::string_view text, Color fallback) {
    return resolve_with_theme(text, fallback, Theme::current());
}

void ResolvedPaint::overlay(const ResolvedPaint& other) {
    if (other.has_background) { has_background = true; background = other.background; }
    if (other.has_border_color) { has_border_color = true; border_color = other.border_color; }
    if (other.has_text_color) { has_text_color = true; text_color = other.text_color; }
    if (other.has_border_width) { has_border_width = true; border_width = other.border_width; }
    if (other.has_radius) {
        if (!has_radius) {
            radius = other.radius;
            has_radius = true;
        } else {
            if (other.radius.tl >= 0.0f) radius.tl = other.radius.tl;
            if (other.radius.tr >= 0.0f) radius.tr = other.radius.tr;
            if (other.radius.br >= 0.0f) radius.br = other.radius.br;
            if (other.radius.bl >= 0.0f) radius.bl = other.radius.bl;
        }
    }
    if (other.has_shadow) { has_shadow = true; shadows = other.shadows; }
    if (other.has_border_gradient) {
        has_border_gradient = true;
        border_gradient = other.border_gradient;
    }
    if (other.has_background_gradient) {
        has_background_gradient = true;
        background_gradient = other.background_gradient;
    }
    if (other.has_beam) { has_beam = true; beam = other.beam; }
    if (other.has_opacity) { has_opacity = true; opacity = other.opacity; }
    if (other.has_clip_path) { has_clip_path = true; clip_path = other.clip_path; }
}

// ── Style resolution ────────────────────────────────────────────────────────

ResolvedStyle resolve_style(const SliderStyle& style, const Theme& theme,
                            bool compact, float track_height, float thumb_size,
                            SliderShape shape, float cube_radius) {
    ResolvedStyle r;
    const float def_track_bw =
        gradient_valid(style.track.border_gradient, theme) ? 1.0f : 0.0f;
    const float def_fill_bw =
        gradient_valid(style.fill.border_gradient, theme) ? 1.0f : 0.0f;
    const float def_thumb_bw = 1.0f;
    const float def_bubble_bw = 1.0f;

    r.disabled_opacity =
        std::clamp(resolve_size(style.disabled_opacity, 0.55f), 0.0f, 1.0f);
    r.label_font_size = resolve_size(style.label_font_size, compact ? 11.0f : 13.0f);
    r.label_gap = resolve_size(style.label_gap, compact ? 3.0f : 4.0f);
    r.description_font_size =
        resolve_size(style.description_font_size, compact ? 10.0f : 11.0f);
    r.description_gap = resolve_size(style.description_gap, compact ? 2.0f : 3.0f);
    r.value_font_size = resolve_size(style.value_font_size, compact ? 11.0f : 12.0f);
    r.value_gap = resolve_size(style.value_gap, compact ? 6.0f : 8.0f);

    r.tick_thickness = resolve_size(style.tick_thickness, compact ? 1.5f : 2.0f);
    r.tick_length = resolve_size(style.tick_length, compact ? 4.0f : 6.0f);
    r.tick_gap = resolve_size(style.tick_gap, compact ? 2.0f : 3.0f);
    r.tick_label_font_size =
        resolve_size(style.tick_label_font_size, compact ? 9.0f : 11.0f);
    r.tick_label_gap = resolve_size(style.tick_label_gap, compact ? 2.0f : 3.0f);

    r.bubble_font_size = resolve_size(style.bubble_font_size, compact ? 10.0f : 12.0f);
    r.bubble_padding_x = resolve_size(style.bubble_padding_x, compact ? 6.0f : 8.0f);
    r.bubble_padding_y = resolve_size(style.bubble_padding_y, compact ? 3.0f : 4.0f);
    r.bubble_border_width = resolve_size(style.bubble_border_width, def_bubble_bw);
    r.bubble_radius = resolve_size(style.bubble_radius, theme.radius_xs);
    r.bubble_gap = resolve_size(style.bubble_gap, compact ? 4.0f : 6.0f);

    r.focus_ring_width = resolve_size(style.focus_ring_width, compact ? 1.5f : 2.0f);
    r.focus_ring_offset = resolve_size(style.focus_ring_offset, compact ? 2.0f : 3.0f);

    const float cube = cube_radius < 0.0f ? theme.radius_xs : cube_radius;
    const float track_radius_default =
        shape == SliderShape::Oval ? track_height * 0.5f
                                   : std::min(cube, track_height * 0.5f);
    const float thumb_radius_default =
        shape == SliderShape::Oval ? thumb_size * 0.5f
                                   : std::min(cube, thumb_size * 0.5f);
    const float track_radius =
        style.track_radius >= 0.0f ? style.track_radius : track_radius_default;
    const float thumb_radius =
        style.thumb_radius >= 0.0f ? style.thumb_radius : thumb_radius_default;
    const float fill_radius =
        style.fill_radius >= 0.0f ? style.fill_radius : track_radius;
    const float track_bw =
        style.track_border_width >= 0.0f ? style.track_border_width : def_track_bw;
    const float fill_bw =
        style.fill_border_width >= 0.0f ? style.fill_border_width : def_fill_bw;
    const float thumb_bw =
        style.thumb_border_width >= 0.0f ? style.thumb_border_width : def_thumb_bw;
    const float focus_radius = style.focus_ring_radius >= 0.0f
                                   ? style.focus_ring_radius
                                   : thumb_radius + r.focus_ring_offset;

    // Flat colour defaults (theme-derived, never a hardcoded dark palette).
    const Color track_bg = resolve_with_theme(style.track_background, theme.surface_alt, theme);
    const Color track_border =
        resolve_with_theme(style.track_border_color, theme.border, theme);
    const Color fill_bg = resolve_with_theme(style.fill_background, theme.primary, theme);
    const Color fill_border =
        resolve_with_theme(style.fill_border_color, colors::transparent, theme);
    const Color thumb_bg = resolve_with_theme(style.thumb_background, theme.fg, theme);
    const Color thumb_border =
        resolve_with_theme(style.thumb_border_color, theme.border, theme);
    const Color tick_color = resolve_with_theme(style.tick_color, theme.fg_muted, theme);
    const Color tick_label_color =
        resolve_with_theme(style.tick_label_color, theme.fg_muted, theme);
    const Color label_color = resolve_with_theme(style.label_color, theme.fg, theme);
    const Color description_color =
        resolve_with_theme(style.description_color, theme.fg_muted, theme);
    const Color value_color = resolve_with_theme(style.value_color, theme.fg, theme);
    const Color bubble_bg = resolve_with_theme(style.bubble_background, theme.surface, theme);
    const Color bubble_border =
        resolve_with_theme(style.bubble_border_color, theme.border, theme);
    const Color bubble_text =
        resolve_with_theme(style.bubble_text_color, theme.fg, theme);
    const Color focus_border =
        resolve_with_theme(style.focus_ring_border_color, theme.primary, theme);

    // Base paints.
    r.root = ResolvedPartStyle{};
    r.root.base = resolve_base_paint(style.root, theme, colors::transparent,
                                     colors::transparent, false, colors::transparent, 0.0f,
                                     radius4_of(0.0f));
    resolve_all_states(style.root, theme, r.root);

    r.track = ResolvedPartStyle{};
    r.track.base = resolve_base_paint(style.track, theme, track_bg, track_border, false,
                                      colors::transparent, track_bw,
                                      radius4_of(track_radius));
    resolve_all_states(style.track, theme, r.track);

    r.fill = ResolvedPartStyle{};
    r.fill.base = resolve_base_paint(style.fill, theme, fill_bg, fill_border, false,
                                     colors::transparent, fill_bw,
                                     radius4_of(fill_radius));
    resolve_all_states(style.fill, theme, r.fill);

    r.thumb = ResolvedPartStyle{};
    r.thumb.base = resolve_base_paint(style.thumb, theme, thumb_bg, thumb_border, false,
                                      colors::transparent, thumb_bw,
                                      radius4_of(thumb_radius));
    resolve_all_states(style.thumb, theme, r.thumb);

    // Thumb hover/press state defaults: flat overrides then theme defaults.
    if (!r.thumb.hover.has_background && !style.thumb_hover_background.empty()) {
        r.thumb.hover.has_background = true;
        r.thumb.hover.background =
            resolve_with_theme(style.thumb_hover_background, r.thumb.base.background, theme);
    }
    if (!r.thumb.hover.has_border_color) {
        r.thumb.hover.has_border_color = true;
        r.thumb.hover.border_color =
            style.thumb_hover_border_color.empty()
                ? theme.primary
                : resolve_with_theme(style.thumb_hover_border_color, theme.primary, theme);
    }
    if (!r.thumb.press.has_background) {
        r.thumb.press.has_background = true;
        r.thumb.press.background =
            style.thumb_press_background.empty()
                ? theme.primary
                : resolve_with_theme(style.thumb_press_background, theme.primary, theme);
    }
    if (!r.thumb.press.has_border_color) {
        r.thumb.press.has_border_color = true;
        r.thumb.press.border_color =
            style.thumb_press_border_color.empty()
                ? theme.primary
                : resolve_with_theme(style.thumb_press_border_color, theme.primary, theme);
    }

    // Upper range thumb inherits the thumb style and layers explicit overrides.
    r.thumb_upper = r.thumb;
    r.thumb_upper.base = resolve_base_paint(
        style.thumb_upper, theme, r.thumb.base.background, r.thumb.base.border_color,
        r.thumb.base.has_text_color, r.thumb.base.text_color, r.thumb.base.border_width,
        r.thumb.base.radius);
    r.thumb_upper.hover.overlay(resolve_state_paint(style.thumb_upper.hover, theme));
    r.thumb_upper.press.overlay(resolve_state_paint(style.thumb_upper.press, theme));
    r.thumb_upper.disabled.overlay(resolve_state_paint(style.thumb_upper.disabled, theme));
    r.thumb_upper.focus.overlay(resolve_state_paint(style.thumb_upper.focus, theme));

    r.ticks = ResolvedPartStyle{};
    r.ticks.base = resolve_base_paint(
        style.ticks, theme, tick_color, colors::transparent, false, colors::transparent,
        0.0f, radius4_of(r.tick_thickness * 0.5f));
    resolve_all_states(style.ticks, theme, r.ticks);

    r.tick_labels = ResolvedPartStyle{};
    r.tick_labels.base = resolve_base_paint(style.tick_labels, theme, colors::transparent,
                                            colors::transparent, true, tick_label_color, 0.0f,
                                            radius4_of(0.0f));
    resolve_all_states(style.tick_labels, theme, r.tick_labels);

    r.label = ResolvedPartStyle{};
    r.label.base = resolve_base_paint(style.label, theme, colors::transparent,
                                      colors::transparent, true, label_color, 0.0f,
                                      radius4_of(0.0f));
    resolve_all_states(style.label, theme, r.label);

    r.description = ResolvedPartStyle{};
    r.description.base = resolve_base_paint(style.description, theme, colors::transparent,
                                            colors::transparent, true, description_color,
                                            0.0f, radius4_of(0.0f));
    resolve_all_states(style.description, theme, r.description);

    r.value = ResolvedPartStyle{};
    r.value.base = resolve_base_paint(style.value, theme, colors::transparent,
                                      colors::transparent, true, value_color, 0.0f,
                                      radius4_of(0.0f));
    resolve_all_states(style.value, theme, r.value);

    r.bubble = ResolvedPartStyle{};
    r.bubble.base = resolve_base_paint(style.bubble, theme, bubble_bg, bubble_border, true,
                                       bubble_text, r.bubble_border_width,
                                       radius4_of(r.bubble_radius));
    resolve_all_states(style.bubble, theme, r.bubble);

    r.focus_ring = ResolvedPartStyle{};
    r.focus_ring.base = resolve_base_paint(
        style.focus_ring, theme, colors::transparent, focus_border, false,
        colors::transparent, r.focus_ring_width, radius4_of(focus_radius));
    resolve_all_states(style.focus_ring, theme, r.focus_ring);

    return r;
}

} // namespace bamboo::slider::logic
