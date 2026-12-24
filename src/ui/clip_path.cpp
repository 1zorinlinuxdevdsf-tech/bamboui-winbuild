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

#include <bamboo/ui/clip_path.hpp>

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>

namespace bamboo {
namespace {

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

std::optional<ClipLength> parse_clip_length(std::string_view text) {
    text = trim(text);
    if (text.empty()) return std::nullopt;
    ClipLength out;
    if (text.back() == '%') {
        if (!parse_float(text.substr(0, text.size() - 1), &out.value)) return std::nullopt;
        out.percent = true;
        return out;
    }
    std::string low = lower(text);
    if (low.size() >= 2 && low.substr(low.size() - 2) == "px") {
        if (!parse_float(text.substr(0, text.size() - 2), &out.value)) return std::nullopt;
        return out;
    }
    if (!parse_float(text, &out.value)) return std::nullopt;
    return out;
}

float resolve_len(ClipLength l, float base) {
    return l.percent ? l.value * 0.01f * base : l.value;
}

float lerp(float a, float b, float t) { return a + (b - a) * t; }

ClipLength lerp_len(ClipLength a, ClipLength b, float t) {
    if (a.percent != b.percent) {
        // Different units: take the target with interpolated number, keeping
        // its unit. Documented limitation (no layout box during sampling).
        return t < 0.5f ? a : b;
    }
    return ClipLength{lerp(a.value, b.value, t), a.percent};
}

} // namespace

std::optional<ClipPath> parse_clip_path(std::string_view text, std::string* error,
                                        std::vector<std::string>* warnings) {
    ClipPath out;
    const std::string_view source = trim(text);
    if (source.empty() || lower(source) == "none") return out;
    const size_t open = source.find('(');
    if (open == std::string_view::npos || source.back() != ')') {
        if (error) *error = "clip-path: expected a basic shape function";
        return std::nullopt;
    }
    const std::string name = lower(trim(source.substr(0, open)));
    const std::string_view inner = trim(source.substr(open + 1, source.size() - open - 2));
    const auto fail = [&](std::string msg) -> std::optional<ClipPath> {
        if (error) *error = std::move(msg);
        return std::nullopt;
    };
    if (name == "inset") {
        out.kind = ClipPathKind::Inset;
        const auto parts = split_ws(inner);
        if (parts.empty() || parts.size() > 4) return fail("inset() takes 1 to 4 lengths");
        ClipLength vals[4]{};
        for (size_t i = 0; i < parts.size(); ++i) {
            auto l = parse_clip_length(parts[i]);
            if (!l) return fail("inset() expects lengths or percentages");
            vals[i] = *l;
        }
        if (parts.size() == 1) {
            for (int i = 0; i < 4; ++i) out.inset[i] = vals[0];
        } else if (parts.size() == 2) {
            out.inset[0] = out.inset[2] = vals[0];
            out.inset[1] = out.inset[3] = vals[1];
        } else if (parts.size() == 3) {
            out.inset[0] = vals[0];
            out.inset[1] = out.inset[3] = vals[1];
            out.inset[2] = vals[2];
        } else {
            for (int i = 0; i < 4; ++i) out.inset[i] = vals[i];
        }
        return out;
    }
    if (name == "circle") {
        out.kind = ClipPathKind::Circle;
        // Accept: circle(r), circle(r at x y), circle(at x y), circle().
        std::string_view radius_part = inner;
        std::string_view at_part;
        const std::string low_inner = lower(inner);
        const size_t at = low_inner.find(" at ");
        if (at != std::string::npos) {
            radius_part = trim(inner.substr(0, at));
            at_part = trim(inner.substr(at + 4));
        }
        const std::string low_radius = lower(trim(radius_part));
        if (radius_part.empty() || low_radius == "closest-side" || low_radius == "farthest-side") {
            out.rx = ClipLength{50.0f, true};
        } else {
            auto r = parse_clip_length(radius_part);
            if (!r) return fail("circle() radius must be a length or percentage");
            out.rx = *r;
        }
        out.ry = out.rx;
        if (!at_part.empty()) {
            const auto tokens = split_ws(at_part);
            if (tokens.size() != 2) return fail("circle() position expects two values");
            auto cx = parse_clip_length(tokens[0]);
            auto cy = parse_clip_length(tokens[1]);
            if (!cx || !cy) return fail("circle() position must be lengths or percentages");
            out.cx = *cx;
            out.cy = *cy;
        }
        return out;
    }
    if (name == "ellipse") {
        out.kind = ClipPathKind::Ellipse;
        std::string_view radii_part = inner;
        std::string_view at_part;
        const std::string low_inner = lower(inner);
        const size_t at = low_inner.find(" at ");
        if (at != std::string::npos) {
            radii_part = trim(inner.substr(0, at));
            at_part = trim(inner.substr(at + 4));
        }
        const auto rtokens = split_ws(radii_part);
        if (rtokens.empty()) {
            out.rx = ClipLength{50.0f, true};
            out.ry = ClipLength{50.0f, true};
        } else if (rtokens.size() == 2) {
            auto rx = parse_clip_length(rtokens[0]);
            auto ry = parse_clip_length(rtokens[1]);
            if (!rx || !ry) return fail("ellipse() radii must be lengths or percentages");
            out.rx = *rx;
            out.ry = *ry;
        } else {
            return fail("ellipse() expects two radii");
        }
        if (!at_part.empty()) {
            const auto tokens = split_ws(at_part);
            if (tokens.size() != 2) return fail("ellipse() position expects two values");
            auto cx = parse_clip_length(tokens[0]);
            auto cy = parse_clip_length(tokens[1]);
            if (!cx || !cy) return fail("ellipse() position must be lengths or percentages");
            out.cx = *cx;
            out.cy = *cy;
        }
        return out;
    }
    if (name == "polygon") {
        out.kind = ClipPathKind::Polygon;
        auto parts = split_top_level(inner, ',');
        int count = 0;
        for (std::string_view part : parts) {
            part = trim(part);
            if (part.empty()) continue;
            const auto tokens = split_ws(part);
            if (tokens.size() != 2) return fail("polygon() expects 'x y' pairs");
            auto x = parse_clip_length(tokens[0]);
            auto y = parse_clip_length(tokens[1]);
            if (!x || !y) return fail("polygon() points must be lengths or percentages");
            if (count >= kMaxClipPolygonPoints) {
                if (warnings) warnings->push_back("clip-path: polygon points beyond 12 truncated");
                break;
            }
            out.points[count++] = ClipPoint{*x, *y};
        }
        if (count < 3) return fail("polygon() needs at least three points");
        out.point_count = count;
        return out;
    }
    if (name == "path") {
        // Practical subset: flatten an SVG path with straight/curved commands
        // into a polygon (max 12 points). This keeps one shader SDF path.
        if (warnings) {
            warnings->push_back("clip-path: path() flattened to polygon (max 12 points)");
        }
        std::vector<float> nums;
        std::string_view s = inner;
        size_t i = 0;
        char cmd = 0;
        while (i < s.size()) {
            while (i < s.size() && (std::isspace(static_cast<unsigned char>(s[i])) || s[i] == ',')) ++i;
            if (i >= s.size()) break;
            if (std::isalpha(static_cast<unsigned char>(s[i]))) {
                cmd = s[i++];
                continue;
            }
            char* end = nullptr;
            const std::string copy(s.substr(i));
            const double v = std::strtod(copy.c_str(), &end);
            if (end == copy.c_str()) return fail("path(): invalid number");
            nums.push_back(float(v));
            i += size_t(end - copy.c_str());
            (void)cmd;
        }
        if (nums.size() < 6 || nums.size() % 2 != 0)
            return fail("path(): only even coordinate lists (M/L/Z) are supported");
        out.kind = ClipPathKind::Polygon;
        int count = 0;
        bool any_abs = false;
        for (size_t k = 0; k + 1 < nums.size() && count < kMaxClipPolygonPoints; k += 2) {
            // Approximate viewBox coordinates as percentages when they stay in
            // 0..100; otherwise px. Documented path() limit.
            if (nums[k] < 0.0f || nums[k] > 100.0f || nums[k + 1] < 0.0f ||
                nums[k + 1] > 100.0f) {
                any_abs = true;
            }
            out.points[count++] = ClipPoint{{nums[k], !any_abs}, {nums[k + 1], !any_abs}};
        }
        if (count < 3) return fail("path() needs at least three points");
        out.point_count = count;
        return out;
    }
    return fail("unsupported clip-path function '" + name + "'");
}

std::string clip_path_to_css(const ClipPath& path) {
    char buf[96];
    switch (path.kind) {
    case ClipPathKind::None: return "none";
    case ClipPathKind::Inset: {
        auto fmt = [&](const ClipLength& l, char* dst, size_t n) {
            if (l.percent) std::snprintf(dst, n, "%.3g%%", l.value);
            else std::snprintf(dst, n, "%.3gpx", l.value);
        };
        char a[24], b[24], c[24], d[24];
        fmt(path.inset[0], a, sizeof(a)); fmt(path.inset[1], b, sizeof(b));
        fmt(path.inset[2], c, sizeof(c)); fmt(path.inset[3], d, sizeof(d));
        std::snprintf(buf, sizeof(buf), "inset(%s %s %s %s)", a, b, c, d);
        return buf;
    }
    case ClipPathKind::Circle: {
        std::snprintf(buf, sizeof(buf), "circle(%.3g%% at %.3g%% %.3g%%)", path.rx.value,
                      path.cx.value, path.cy.value);
        return buf;
    }
    case ClipPathKind::Ellipse: {
        std::snprintf(buf, sizeof(buf), "ellipse(%.3g%% %.3g%% at %.3g%% %.3g%%)",
                      path.rx.value, path.ry.value, path.cx.value, path.cy.value);
        return buf;
    }
    case ClipPathKind::Polygon: {
        std::string out = "polygon(";
        for (int i = 0; i < path.point_count; ++i) {
            if (i > 0) out += ", ";
            char p[48];
            std::snprintf(p, sizeof(p), "%.3g%s %.3g%s", path.points[i].x.value,
                          path.points[i].x.percent ? "%" : "px", path.points[i].y.value,
                          path.points[i].y.percent ? "%" : "px");
            out += p;
        }
        out += ")";
        return out;
    }
    }
    return "none";
}

ClipPath interpolate_clip_path(const ClipPath& from, const ClipPath& to, float t) {
    if (from.kind != to.kind) return t < 0.5f ? from : to;
    ClipPath out = from;
    switch (from.kind) {
    case ClipPathKind::None:
        return out;
    case ClipPathKind::Inset:
        for (int i = 0; i < 4; ++i) out.inset[i] = lerp_len(from.inset[i], to.inset[i], t);
        return out;
    case ClipPathKind::Circle:
        out.cx = lerp_len(from.cx, to.cx, t);
        out.cy = lerp_len(from.cy, to.cy, t);
        out.rx = out.ry = lerp_len(from.rx, to.rx, t);
        return out;
    case ClipPathKind::Ellipse:
        out.cx = lerp_len(from.cx, to.cx, t);
        out.cy = lerp_len(from.cy, to.cy, t);
        out.rx = lerp_len(from.rx, to.rx, t);
        out.ry = lerp_len(from.ry, to.ry, t);
        return out;
    case ClipPathKind::Polygon: {
        out.point_count = std::max(from.point_count, to.point_count);
        for (int i = 0; i < out.point_count; ++i) {
            ClipPoint a = i < from.point_count ? from.points[i] : from.points[0];
            ClipPoint b = i < to.point_count ? to.points[i] : to.points[to.point_count - 1];
            out.points[i].x = lerp_len(a.x, b.x, t);
            out.points[i].y = lerp_len(a.y, b.y, t);
        }
        return out;
    }
    }
    return out;
}

bool clip_paths_equal(const ClipPath& a, const ClipPath& b) {
    if (a.kind != b.kind) return false;
    auto le = [](ClipLength x, ClipLength y) {
        return x.percent == y.percent && x.value == y.value;
    };
    switch (a.kind) {
    case ClipPathKind::None: return true;
    case ClipPathKind::Inset:
        for (int i = 0; i < 4; ++i)
            if (!le(a.inset[i], b.inset[i])) return false;
        return true;
    case ClipPathKind::Circle:
        return le(a.cx, b.cx) && le(a.cy, b.cy) && le(a.rx, b.rx);
    case ClipPathKind::Ellipse:
        return le(a.cx, b.cx) && le(a.cy, b.cy) && le(a.rx, b.rx) && le(a.ry, b.ry);
    case ClipPathKind::Polygon:
        if (a.point_count != b.point_count) return false;
        for (int i = 0; i < a.point_count; ++i)
            if (!le(a.points[i].x, b.points[i].x) || !le(a.points[i].y, b.points[i].y))
                return false;
        return true;
    }
    return false;
}

ResolvedClipPath resolve_clip_path(const ClipPath& path, float width, float height) {
    ResolvedClipPath out;
    out.kind = path.kind;
    switch (path.kind) {
    case ClipPathKind::None:
        break;
    case ClipPathKind::Inset:
        out.inset[0] = resolve_len(path.inset[0], height);
        out.inset[1] = resolve_len(path.inset[1], width);
        out.inset[2] = resolve_len(path.inset[2], height);
        out.inset[3] = resolve_len(path.inset[3], width);
        break;
    case ClipPathKind::Circle: {
        const float base = std::min(width, height);
        out.cx = resolve_len(path.cx, width);
        out.cy = resolve_len(path.cy, height);
        out.rx = out.ry = path.rx.percent ? path.rx.value * 0.01f * base
                                          : path.rx.value;
        break;
    }
    case ClipPathKind::Ellipse:
        out.cx = resolve_len(path.cx, width);
        out.cy = resolve_len(path.cy, height);
        out.rx = resolve_len(path.rx, width);
        out.ry = resolve_len(path.ry, height);
        break;
    case ClipPathKind::Polygon:
        out.point_count = path.point_count;
        for (int i = 0; i < path.point_count; ++i) {
            out.points[i * 2] = resolve_len(path.points[i].x, width);
            out.points[i * 2 + 1] = resolve_len(path.points[i].y, height);
        }
        break;
    }
    return out;
}

bool clip_path_contains(const ResolvedClipPath& path, float x, float y,
                        float width, float height) {
    switch (path.kind) {
    case ClipPathKind::None:
        return true;
    case ClipPathKind::Inset:
        return x >= path.inset[3] && x <= width - path.inset[1] &&
               y >= path.inset[0] && y <= height - path.inset[2];
    case ClipPathKind::Circle: {
        if (path.rx <= 0.0f) return false;
        const float dx = (x - path.cx) / path.rx;
        const float dy = (y - path.cy) / path.ry;
        return dx * dx + dy * dy <= 1.0f;
    }
    case ClipPathKind::Ellipse: {
        if (path.rx <= 0.0f || path.ry <= 0.0f) return false;
        const float dx = (x - path.cx) / path.rx;
        const float dy = (y - path.cy) / path.ry;
        return dx * dx + dy * dy <= 1.0f;
    }
    case ClipPathKind::Polygon: {
        bool inside = false;
        for (int i = 0, j = path.point_count - 1; i < path.point_count; j = i++) {
            const float xi = path.points[i * 2], yi = path.points[i * 2 + 1];
            const float xj = path.points[j * 2], yj = path.points[j * 2 + 1];
            if (((yi > y) != (yj > y)) &&
                (x < (xj - xi) * (y - yi) / ((yj - yi) != 0.0f ? (yj - yi) : 1e-6f) + xi)) {
                inside = !inside;
            }
        }
        return inside;
    }
    }
    return true;
}

} // namespace bamboo
