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

#include <bamboo/anim/Timing.hpp>

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <utility>

namespace bamboo::anim {

namespace {

constexpr float kPi = 3.14159265358979323846f;
constexpr float kEps = 1e-6f;
constexpr int kBezierIterations = 8;
constexpr int kBisectionIterations = 60;
constexpr float kSpringSoftDamping = 5.5f;
constexpr float kSpringSoftFrequency = 9.5f;
constexpr float kSpringSnappyDamping = 9.0f;
constexpr float kSpringSnappyFrequency = 14.0f;

float clamp01(float u) { return u < 0.0f ? 0.0f : (u > 1.0f ? 1.0f : u); }

float spring_value(float u, float damping, float frequency) {
    const auto raw = [&](float x) {
        return 1.0f - std::exp(-damping * x) * std::cos(frequency * x);
    };
    const float residual = 1.0f - raw(1.0f);
    return raw(u) + residual * u;
}

float out_bounce(float u) {
    constexpr float n1 = 7.5625f;
    constexpr float d1 = 2.75f;
    if (u < 1.0f / d1) return n1 * u * u;
    if (u < 2.0f / d1) {
        const float x = u - 1.5f / d1;
        return n1 * x * x + 0.75f;
    }
    if (u < 2.5f / d1) {
        const float x = u - 2.25f / d1;
        return n1 * x * x + 0.9375f;
    }
    const float x = u - 2.625f / d1;
    return n1 * x * x + 0.984375f;
}

float cubic_component(float t, float p1, float p2) {
    const float inv = 1.0f - t;
    return 3.0f * inv * inv * t * p1 + 3.0f * inv * t * t * p2 + t * t * t;
}

float cubic_derivative(float t, float p1, float p2) {
    const float inv = 1.0f - t;
    return 3.0f * inv * inv * p1 + 6.0f * inv * t * (p2 - p1) +
           3.0f * t * t * (1.0f - p2);
}

float cubic_bezier(float u, float x1, float y1, float x2, float y2) {
    u = clamp01(u);
    if (u <= 0.0f) return 0.0f;
    if (u >= 1.0f) return 1.0f;
    // A bezier with identity x control points is a plain polynomial in x.
    if (std::fabs(x1 - 1.0f / 3.0f) < kEps &&
        std::fabs(x2 - 2.0f / 3.0f) < kEps) {
        return cubic_component(u, y1, y2);
    }
    float t = u;
    for (int i = 0; i < kBezierIterations; ++i) {
        const float x = cubic_component(t, x1, x2) - u;
        if (std::fabs(x) < 1e-7f) break;
        const float d = cubic_derivative(t, x1, x2);
        if (std::fabs(d) < 1e-7f) break;
        const float next = t - x / d;
        if (next < 0.0f || next > 1.0f) break;
        t = next;
    }
    // Newton can stall near flat regions; bisection is the safety net that
    // guarantees the solver converges for every valid (x1, x2) pair.
    float lo = 0.0f;
    float hi = 1.0f;
    float x_at_t = cubic_component(t, x1, x2);
    if (std::fabs(x_at_t - u) > 1e-6f) {
        for (int i = 0; i < kBisectionIterations; ++i) {
            const float mid = 0.5f * (lo + hi);
            const float x = cubic_component(mid, x1, x2);
            if (x < u) lo = mid;
            else hi = mid;
        }
        t = 0.5f * (lo + hi);
    }
    return cubic_component(t, y1, y2);
}

float steps_value(float u, int count, StepPosition position) {
    if (count <= 0) return u;
    u = clamp01(u);
    const float n = float(count);
    const float scaled = u * n;
    switch (position) {
    case StepPosition::JumpStart: {
        if (u >= 1.0f) return 1.0f;
        return std::min(1.0f, (std::floor(scaled) + 1.0f) / n);
    }
    case StepPosition::JumpEnd: {
        if (u >= 1.0f) return 1.0f;
        return std::floor(scaled) / n;
    }
    case StepPosition::JumpNone: {
        if (count < 2) return u;
        if (u >= 1.0f) return 1.0f;
        return std::min(1.0f, std::floor(scaled) / (n - 1.0f));
    }
    case StepPosition::JumpBoth: {
        return std::min(1.0f, (std::floor(scaled) + 1.0f) / (n + 1.0f));
    }
    }
    return u;
}

float linear_stops_value(const std::vector<LinearStop>& stops, float u) {
    if (stops.empty()) return clamp01(u);
    u = clamp01(u);
    const LinearStop& first = stops.front();
    if (u <= first.input) return first.output;
    for (size_t i = 0; i + 1 < stops.size(); ++i) {
        const LinearStop& a = stops[i];
        const LinearStop& b = stops[i + 1];
        if (u <= b.input) {
            const float span = b.input - a.input;
            if (span <= 1e-6f) return b.output;
            const float k = (u - a.input) / span;
            return a.output + (b.output - a.output) * k;
        }
    }
    return stops.back().output;
}

std::string_view trim(std::string_view text) {
    while (!text.empty() && std::isspace(static_cast<unsigned char>(text.front()))) {
        text.remove_prefix(1);
    }
    while (!text.empty() && std::isspace(static_cast<unsigned char>(text.back()))) {
        text.remove_suffix(1);
    }
    return text;
}

std::string format_float(float value) {
    char buffer[64];
    std::snprintf(buffer, sizeof(buffer), "%.6g", double(value));
    return std::string(buffer);
}

std::optional<float> parse_number(std::string_view text) {
    std::string copy(trim(text));
    if (copy.empty()) return std::nullopt;
    char* end = nullptr;
    const double value = std::strtod(copy.c_str(), &end);
    if (!end || *end != '\0' || !std::isfinite(value)) return std::nullopt;
    return float(value);
}

std::vector<std::string_view> split_args(std::string_view text, char delim) {
    std::vector<std::string_view> out;
    size_t start = 0;
    for (size_t i = 0; i <= text.size(); ++i) {
        if (i == text.size() || text[i] == delim) {
            out.push_back(trim(text.substr(start, i - start)));
            start = i + 1;
        }
    }
    return out;
}

} // namespace

TimingFunction TimingFunction::linear() {
    TimingFunction f;
    f.kind = TimingKind::Linear;
    return f;
}

TimingFunction TimingFunction::ease() {
    return cubic(0.25f, 0.1f, 0.25f, 1.0f);
}

TimingFunction TimingFunction::cubic(float x1, float y1, float x2, float y2) {
    TimingFunction f;
    f.kind = TimingKind::CubicBezier;
    f.x1 = x1;
    f.y1 = y1;
    f.x2 = x2;
    f.y2 = y2;
    return f;
}

TimingFunction TimingFunction::step(int count, StepPosition position) {
    TimingFunction f;
    f.kind = TimingKind::Steps;
    f.steps = count;
    f.step_position = position;
    return f;
}

TimingFunction TimingFunction::legacy(std::string_view name) {
    TimingFunction f;
    const auto easing = parse_easing_name(name);
    if (!easing || *easing == Easing::Linear) {
        f.kind = TimingKind::Linear;
        return f;
    }
    if (*easing == Easing::SpringSoft) {
        return spring(kSpringSoftDamping, kSpringSoftFrequency);
    }
    if (*easing == Easing::SpringSnappy) {
        return spring(kSpringSnappyDamping, kSpringSnappyFrequency);
    }
    f.kind = TimingKind::Legacy;
    f.easing = *easing;
    return f;
}

TimingFunction TimingFunction::spring(float damping, float frequency) {
    TimingFunction f;
    f.kind = TimingKind::Spring;
    // Reuse the generic legacy slots to carry spring parameters without
    // growing the public structure.
    f.x1 = damping;
    f.x2 = frequency;
    return f;
}

float TimingFunction::evaluate(float u) const {
    switch (kind) {
    case TimingKind::Linear: return clamp01(u);
    case TimingKind::CubicBezier: return cubic_bezier(u, x1, y1, x2, y2);
    case TimingKind::Steps: return steps_value(u, steps, step_position);
    case TimingKind::LinearStops: return linear_stops_value(stops, u);
    case TimingKind::Legacy: return evaluate_easing(easing, u);
    case TimingKind::Spring:
        return spring_value(clamp01(u), x1 > 0.0f ? x1 : kSpringSoftDamping,
                            x2 > 0.0f ? x2 : kSpringSoftFrequency);
    }
    return clamp01(u);
}

bool TimingFunction::valid(std::string* error) const {
    const auto fail = [&](const char* message) {
        if (error) *error = message;
        return false;
    };
    switch (kind) {
    case TimingKind::Linear:
    case TimingKind::Legacy:
    case TimingKind::Spring:
        return true;
    case TimingKind::CubicBezier:
        if (!std::isfinite(x1) || !std::isfinite(y1) || !std::isfinite(x2) ||
            !std::isfinite(y2)) {
            return fail("cubic-bezier values must be finite");
        }
        if (x1 < 0.0f || x1 > 1.0f || x2 < 0.0f || x2 > 1.0f) {
            return fail("cubic-bezier x1 and x2 must be in [0, 1]");
        }
        return true;
    case TimingKind::Steps:
        if (steps <= 0) return fail("steps() needs a positive integer count");
        if (step_position == StepPosition::JumpNone && steps < 2) {
            return fail("steps(n, jump-none) needs n >= 2");
        }
        return true;
    case TimingKind::LinearStops:
        if (stops.empty()) return fail("linear() needs at least one stop");
        for (size_t i = 0; i < stops.size(); ++i) {
            if (!std::isfinite(stops[i].output) || !std::isfinite(stops[i].input)) {
                return fail("linear() stop values must be finite");
            }
            if (stops[i].input < 0.0f || stops[i].input > 1.0f) {
                return fail("linear() input positions must be in [0, 1]");
            }
            if (i > 0 && stops[i].input < stops[i - 1].input) {
                return fail("linear() input positions must be non-decreasing");
            }
        }
        return true;
    }
    return fail("unknown timing function kind");
}

std::string TimingFunction::to_css() const {
    switch (kind) {
    case TimingKind::Linear: return "linear";
    case TimingKind::CubicBezier:
        return "cubic-bezier(" + format_float(x1) + ", " + format_float(y1) + ", " +
               format_float(x2) + ", " + format_float(y2) + ")";
    case TimingKind::Steps: {
        const char* position = "jump-end";
        switch (step_position) {
        case StepPosition::JumpStart: position = "jump-start"; break;
        case StepPosition::JumpEnd: position = "jump-end"; break;
        case StepPosition::JumpNone: position = "jump-none"; break;
        case StepPosition::JumpBoth: position = "jump-both"; break;
        }
        return "steps(" + std::to_string(steps) + ", " + position + ")";
    }
    case TimingKind::LinearStops: {
        std::string out = "linear(";
        for (size_t i = 0; i < stops.size(); ++i) {
            if (i) out += ", ";
            out += format_float(stops[i].output);
            if (stops[i].input > 0.0f || i > 0) {
                out += " " + format_float(stops[i].input * 100.0f) + "%";
            }
        }
        out += ")";
        return out;
    }
    case TimingKind::Legacy: return std::string(easing_name(easing));
    case TimingKind::Spring:
        return "spring_soft";
    }
    return "linear";
}

std::optional<Easing> parse_easing_name(std::string_view name) {
    name = trim(name);
    struct Entry {
        std::string_view name;
        Easing easing;
    };
    static constexpr Entry kEntries[] = {
        {"linear", Easing::Linear},
        {"in_quad", Easing::InQuad}, {"out_quad", Easing::OutQuad}, {"in_out_quad", Easing::InOutQuad},
        {"in_cubic", Easing::InCubic}, {"out_cubic", Easing::OutCubic}, {"in_out_cubic", Easing::InOutCubic},
        {"in_quart", Easing::InQuart}, {"out_quart", Easing::OutQuart}, {"in_out_quart", Easing::InOutQuart},
        {"in_quint", Easing::InQuint}, {"out_quint", Easing::OutQuint}, {"in_out_quint", Easing::InOutQuint},
        {"in_sine", Easing::InSine}, {"out_sine", Easing::OutSine}, {"in_out_sine", Easing::InOutSine},
        {"in_expo", Easing::InExpo}, {"out_expo", Easing::OutExpo}, {"in_out_expo", Easing::InOutExpo},
        {"in_circ", Easing::InCirc}, {"out_circ", Easing::OutCirc}, {"in_out_circ", Easing::InOutCirc},
        {"in_back", Easing::InBack}, {"out_back", Easing::OutBack}, {"in_out_back", Easing::InOutBack},
        {"in_elastic", Easing::InElastic}, {"out_elastic", Easing::OutElastic}, {"in_out_elastic", Easing::InOutElastic},
        {"in_bounce", Easing::InBounce}, {"out_bounce", Easing::OutBounce}, {"in_out_bounce", Easing::InOutBounce},
        {"spring_soft", Easing::SpringSoft}, {"spring_snappy", Easing::SpringSnappy},
    };
    for (const Entry& entry : kEntries) {
        if (entry.name == name) return entry.easing;
    }
    return std::nullopt;
}

const char* easing_name(Easing easing) {
    switch (easing) {
    case Easing::Linear: return "linear";
    case Easing::InQuad: return "in_quad";
    case Easing::OutQuad: return "out_quad";
    case Easing::InOutQuad: return "in_out_quad";
    case Easing::InCubic: return "in_cubic";
    case Easing::OutCubic: return "out_cubic";
    case Easing::InOutCubic: return "in_out_cubic";
    case Easing::InQuart: return "in_quart";
    case Easing::OutQuart: return "out_quart";
    case Easing::InOutQuart: return "in_out_quart";
    case Easing::InQuint: return "in_quint";
    case Easing::OutQuint: return "out_quint";
    case Easing::InOutQuint: return "in_out_quint";
    case Easing::InSine: return "in_sine";
    case Easing::OutSine: return "out_sine";
    case Easing::InOutSine: return "in_out_sine";
    case Easing::InExpo: return "in_expo";
    case Easing::OutExpo: return "out_expo";
    case Easing::InOutExpo: return "in_out_expo";
    case Easing::InCirc: return "in_circ";
    case Easing::OutCirc: return "out_circ";
    case Easing::InOutCirc: return "in_out_circ";
    case Easing::InBack: return "in_back";
    case Easing::OutBack: return "out_back";
    case Easing::InOutBack: return "in_out_back";
    case Easing::InElastic: return "in_elastic";
    case Easing::OutElastic: return "out_elastic";
    case Easing::InOutElastic: return "in_out_elastic";
    case Easing::InBounce: return "in_bounce";
    case Easing::OutBounce: return "out_bounce";
    case Easing::InOutBounce: return "in_out_bounce";
    case Easing::SpringSoft: return "spring_soft";
    case Easing::SpringSnappy: return "spring_snappy";
    }
    return "linear";
}

float evaluate_easing(Easing easing, float u) {
    u = clamp01(u);
    switch (easing) {
    case Easing::Linear: return u;
    case Easing::InQuad: return u * u;
    case Easing::OutQuad: { const float x = 1.0f - u; return 1.0f - x * x; }
    case Easing::InOutQuad:
        return u < 0.5f ? 2.0f * u * u : 1.0f - std::pow(-2.0f * u + 2.0f, 2.0f) * 0.5f;
    case Easing::InCubic: return u * u * u;
    case Easing::OutCubic: { const float x = 1.0f - u; return 1.0f - x * x * x; }
    case Easing::InOutCubic:
        return u < 0.5f ? 4.0f * u * u * u : 1.0f - std::pow(-2.0f * u + 2.0f, 3.0f) * 0.5f;
    case Easing::InQuart: return u * u * u * u;
    case Easing::OutQuart: { const float x = 1.0f - u; return 1.0f - x * x * x * x; }
    case Easing::InOutQuart:
        return u < 0.5f ? 8.0f * u * u * u * u
                        : 1.0f - std::pow(-2.0f * u + 2.0f, 4.0f) * 0.5f;
    case Easing::InQuint: return std::pow(u, 5.0f);
    case Easing::OutQuint: { const float x = 1.0f - u; return 1.0f - std::pow(x, 5.0f); }
    case Easing::InOutQuint:
        return u < 0.5f ? 16.0f * std::pow(u, 5.0f)
                        : 1.0f - std::pow(-2.0f * u + 2.0f, 5.0f) * 0.5f;
    case Easing::InSine: return 1.0f - std::cos(u * kPi * 0.5f);
    case Easing::OutSine: return std::sin(u * kPi * 0.5f);
    case Easing::InOutSine: return 0.5f - 0.5f * std::cos(u * kPi);
    case Easing::InExpo: return u <= 0.0f ? 0.0f : std::pow(2.0f, 10.0f * u - 10.0f);
    case Easing::OutExpo: return u >= 1.0f ? 1.0f : 1.0f - std::pow(2.0f, -10.0f * u);
    case Easing::InOutExpo:
        if (u <= 0.0f) return 0.0f;
        if (u >= 1.0f) return 1.0f;
        return u < 0.5f ? std::pow(2.0f, 20.0f * u - 10.0f) * 0.5f
                        : (2.0f - std::pow(2.0f, -20.0f * u + 10.0f)) * 0.5f;
    case Easing::InCirc: return 1.0f - std::sqrt(std::max(0.0f, 1.0f - u * u));
    case Easing::OutCirc: { const float x = u - 1.0f; return std::sqrt(std::max(0.0f, 1.0f - x * x)); }
    case Easing::InOutCirc:
        return u < 0.5f
                   ? (1.0f - std::sqrt(std::max(0.0f, 1.0f - 4.0f * u * u))) * 0.5f
                   : (std::sqrt(std::max(0.0f, 1.0f - std::pow(-2.0f * u + 2.0f, 2.0f))) + 1.0f) * 0.5f;
    case Easing::InBack: {
        constexpr float c1 = 1.70158f;
        constexpr float c3 = c1 + 1.0f;
        return c3 * u * u * u - c1 * u * u;
    }
    case Easing::OutBack: {
        constexpr float c1 = 1.70158f;
        constexpr float c3 = c1 + 1.0f;
        const float x = u - 1.0f;
        return 1.0f + c3 * x * x * x + c1 * x * x;
    }
    case Easing::InOutBack: {
        constexpr float c1 = 1.70158f;
        constexpr float c2 = c1 * 1.525f;
        if (u < 0.5f) {
            const float x = 2.0f * u;
            return (x * x * ((c2 + 1.0f) * x - c2)) * 0.5f;
        }
        const float x = 2.0f * u - 2.0f;
        return (x * x * ((c2 + 1.0f) * x + c2) + 2.0f) * 0.5f;
    }
    case Easing::OutElastic: {
        if (u <= 0.0f) return 0.0f;
        if (u >= 1.0f) return 1.0f;
        constexpr float c4 = (2.0f * kPi) / 3.0f;
        return std::pow(2.0f, -10.0f * u) * std::sin((u * 10.0f - 0.75f) * c4) + 1.0f;
    }
    case Easing::InElastic: {
        if (u <= 0.0f) return 0.0f;
        if (u >= 1.0f) return 1.0f;
        constexpr float c4 = (2.0f * kPi) / 3.0f;
        return -std::pow(2.0f, 10.0f * u - 10.0f) *
               std::sin((u * 10.0f - 10.75f) * c4);
    }
    case Easing::InOutElastic: {
        if (u <= 0.0f) return 0.0f;
        if (u >= 1.0f) return 1.0f;
        constexpr float c5 = (2.0f * kPi) / 4.5f;
        if (u < 0.5f) {
            return -(std::pow(2.0f, 20.0f * u - 10.0f) *
                     std::sin((20.0f * u - 11.125f) * c5)) * 0.5f;
        }
        return (std::pow(2.0f, -20.0f * u + 10.0f) *
                std::sin((20.0f * u - 11.125f) * c5)) * 0.5f + 1.0f;
    }
    case Easing::OutBounce: return out_bounce(u);
    case Easing::InBounce: return 1.0f - out_bounce(1.0f - u);
    case Easing::InOutBounce:
        return u < 0.5f ? (1.0f - out_bounce(1.0f - 2.0f * u)) * 0.5f
                        : (1.0f + out_bounce(2.0f * u - 1.0f)) * 0.5f;
    case Easing::SpringSoft:
        return spring_value(u, kSpringSoftDamping, kSpringSoftFrequency);
    case Easing::SpringSnappy:
        return spring_value(u, kSpringSnappyDamping, kSpringSnappyFrequency);
    }
    return u;
}

std::optional<TimingFunction> parse_timing_function(std::string_view text,
                                                    std::string* error) {
    const auto fail = [&](std::string message) -> std::optional<TimingFunction> {
        if (error) *error = std::move(message);
        return std::nullopt;
    };
    std::string_view value = trim(text);
    if (value.empty()) return fail("empty timing function");

    // Legacy v1 names first: they contain underscores and never overlap CSS.
    if (const auto legacy = parse_easing_name(value)) {
        TimingFunction out = TimingFunction::legacy(value);
        std::string reason;
        if (!out.valid(&reason)) return fail(reason);
        return out;
    }

    std::string lower(value);
    std::transform(lower.begin(), lower.end(), lower.begin(), [](unsigned char c) {
        return char(std::tolower(c));
    });
    if (lower == "ease") return TimingFunction::ease();
    if (lower == "ease-in") return TimingFunction::cubic(0.42f, 0.0f, 1.0f, 1.0f);
    if (lower == "ease-out") return TimingFunction::cubic(0.0f, 0.0f, 0.58f, 1.0f);
    if (lower == "ease-in-out") return TimingFunction::cubic(0.42f, 0.0f, 0.58f, 1.0f);
    if (lower == "linear") return TimingFunction::linear();
    if (lower == "step-start") return TimingFunction::step(1, StepPosition::JumpStart);
    if (lower == "step-end") return TimingFunction::step(1, StepPosition::JumpEnd);

    const size_t open = lower.find('(');
    if (open == std::string::npos || lower.back() != ')') {
        return fail("unknown timing function '" + std::string(value) + "'");
    }
    const std::string name = lower.substr(0, open);
    const std::string_view inner = value.substr(open + 1, value.size() - open - 2);
    const std::vector<std::string_view> args = split_args(inner, ',');

    if (name == "cubic-bezier") {
        if (args.size() != 4) return fail("cubic-bezier() needs four numbers");
        float nums[4] = {};
        for (int i = 0; i < 4; ++i) {
            const auto parsed = parse_number(args[size_t(i)]);
            if (!parsed) return fail("cubic-bezier() arguments must be numbers");
            nums[i] = *parsed;
        }
        TimingFunction out = TimingFunction::cubic(nums[0], nums[1], nums[2], nums[3]);
        std::string reason;
        if (!out.valid(&reason)) return fail(reason);
        return out;
    }

    if (name == "steps") {
        if (args.empty() || args.size() > 2) return fail("steps() takes 1 or 2 arguments");
        const auto count = parse_number(args[0]);
        if (!count) return fail("steps() first argument must be a positive integer");
        const int n = int(std::lround(*count));
        if (std::fabs(*count - float(n)) > 1e-4f) {
            return fail("steps() first argument must be an integer");
        }
        StepPosition position = StepPosition::JumpEnd;
        if (args.size() == 2) {
            std::string pos(args[1]);
            std::transform(pos.begin(), pos.end(), pos.begin(), [](unsigned char c) {
                return char(std::tolower(c));
            });
            if (pos == "jump-start" || pos == "start") position = StepPosition::JumpStart;
            else if (pos == "jump-end" || pos == "end") position = StepPosition::JumpEnd;
            else if (pos == "jump-none") position = StepPosition::JumpNone;
            else if (pos == "jump-both") position = StepPosition::JumpBoth;
            else return fail("unknown steps() position '" + pos + "'");
        }
        TimingFunction out = TimingFunction::step(n, position);
        std::string reason;
        if (!out.valid(&reason)) return fail(reason);
        return out;
    }

    if (name == "linear") {
        if (args.empty()) return fail("linear() needs at least one stop");
        struct RawStop {
            float output = 0.0f;
            bool has_input = false;
            float input = 0.0f;
        };
        std::vector<RawStop> raw;
        raw.reserve(args.size());
        for (const std::string_view arg : args) {
            if (arg.empty()) return fail("empty stop in linear()");
            size_t split = 0;
            while (split < arg.size() &&
                   !std::isspace(static_cast<unsigned char>(arg[split]))) {
                ++split;
            }
            const auto output = parse_number(arg.substr(0, split));
            if (!output) return fail("linear() stop must start with a number");
            RawStop stop;
            stop.output = *output;
            const std::string_view rest = trim(arg.substr(split));
            if (!rest.empty()) {
                if (rest.back() != '%') return fail("linear() stop input needs a %");
                const auto percent = parse_number(rest.substr(0, rest.size() - 1));
                if (!percent) return fail("linear() stop input must be a percentage");
                stop.has_input = true;
                stop.input = *percent / 100.0f;
            }
            raw.push_back(stop);
        }
        // Distribute omitted inputs evenly between fixed neighbours (CSS rule).
        std::vector<float> inputs(raw.size(), 0.0f);
        size_t i = 0;
        if (!raw[0].has_input) {
            raw[0].input = 0.0f;
            raw[0].has_input = true;
        }
        if (!raw.back().has_input) {
            raw.back().input = 1.0f;
            raw.back().has_input = true;
        }
        while (i < raw.size()) {
            if (raw[i].has_input) {
                inputs[i] = raw[i].input;
                ++i;
                continue;
            }
            size_t j = i;
            while (j < raw.size() && !raw[j].has_input) ++j;
            const float start = raw[i - 1].input;
            const float end = raw[j].input;
            const size_t steps_between = j - i + 1;
            for (size_t k = i; k < j; ++k) {
                inputs[k] = start + (end - start) * float(k - i + 1) / float(steps_between);
            }
            i = j;
        }
        TimingFunction out;
        out.kind = TimingKind::LinearStops;
        out.stops.reserve(raw.size());
        for (size_t k = 0; k < raw.size(); ++k) {
            out.stops.push_back(LinearStop{raw[k].output, inputs[k]});
        }
        std::string reason;
        if (!out.valid(&reason)) return fail(reason);
        return out;
    }

    return fail("unknown timing function '" + std::string(value) + "'");
}

TimingFunction legacy_timing(std::string_view name) {
    if (const auto easing = parse_easing_name(name)) {
        return TimingFunction::legacy(name);
    }
    return TimingFunction::linear();
}

} // namespace bamboo::anim
