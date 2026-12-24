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

#include <bamboo/components/count_up/CountUpApi.hpp>
#include <bamboo/anim/Timing.hpp>
#include <bamboo/components/shader_surface/ShaderSurfaceTypes.hpp>
#include <bamboo/core/app.hpp>
#include <bamboo/ui/theme.hpp>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <functional>
#include <map>
#include <memory>

namespace bamboo::countup {

namespace {
constexpr double kUnitThreshold = 0.9995;
constexpr int kMaxDecimals = 100;
constexpr int kMinDecimals = 0;
constexpr float kMinTextSize = 6.0f;
constexpr float kTickSeconds = 1.0f / 60.0f;
constexpr double kSpringOvershoot = 0.06;
constexpr double kSpringDamped = 3.14159265358979323846 / 0.52;

struct ScaleInfo {
    double size = 1.0;
    std::string label;
    int digits = 0;
};

int unit_for(double value, double& size, std::string& label) {
    struct Unit { double size; const char* label; };
    static constexpr Unit kUnits[4] = {{1e12, "T"}, {1e9, "B"}, {1e6, "M"}, {1e3, "K"}};
    for (const Unit& u : kUnits) {
        if (std::fabs(value) >= u.size * kUnitThreshold) {
            size = u.size;
            label = u.label;
            return 1;
        }
    }
    size = 1.0;
    label.clear();
    return 0;
}

ScaleInfo scale_for(double value, const CountUpProps& props, int places) {
    ScaleInfo out;
    const bool compact = props.format == "compact";
    if (!compact) {
        out.size = 1.0;
        out.digits = places;
        return out;
    }
    std::string label;
    unit_for(value, out.size, label);
    out.label = label;
    if (props.decimals >= 0) {
        out.digits = props.decimals;
    } else if (!label.empty()) {
        out.digits = (std::fabs(value) / out.size < 100.0) ? 1 : 0;
    } else {
        out.digits = places;
    }
    return out;
}

struct SplitNumber {
    bool negative = false;
    std::string int_part;
    std::string frac_part;
};

SplitNumber split_number(double value, int digits, double size, int decimals_opt) {
    const double scaled = std::fabs(value) / (size > 0.0 ? size : 1.0);
    int decimals = decimals_opt;
    if (decimals < 0) decimals = std::min(digits, decimal_places(scaled));
    decimals = std::clamp(decimals, 0, 100);
    char buf[512];
    std::snprintf(buf, sizeof(buf), "%.*f", decimals, scaled);
    std::string fixed(buf);
    SplitNumber out;
    const bool nonzero = fixed.find_first_not_of("0.") != std::string::npos;
    out.negative = value < 0.0 && nonzero;
    const size_t dot = fixed.find('.');
    out.int_part = dot == std::string::npos ? fixed : fixed.substr(0, dot);
    out.frac_part = dot == std::string::npos ? std::string() : fixed.substr(dot + 1);
    if (int(out.frac_part.size()) < digits) out.frac_part.append(size_t(digits - int(out.frac_part.size())), '0');
    if (out.frac_part.empty()) out.int_part = out.int_part.empty() ? "0" : out.int_part;
    return out;
}

std::string group_digits(const std::string& digits, const std::string& separator) {
    if (separator.empty()) return digits;
    std::string out;
    int count = 0;
    for (auto it = digits.rbegin(); it != digits.rend(); ++it) {
        if (count > 0 && count % 3 == 0) out.insert(0, separator);
        out.insert(0, 1, *it);
        ++count;
    }
    return out;
}

double cubic_bezier(double x1, double y1, double x2, double y2, double t) {
    auto bez = [](double u, double a, double b) {
        const double inv = 1.0 - u;
        return 3.0 * inv * inv * u * a + 3.0 * inv * u * u * b + u * u * u;
    };
    double lo = 0.0, hi = 1.0;
    double u = t;
    for (int i = 0; i < 24; ++i) {
        const double x = bez(u, x1, x2);
        if (std::fabs(x - t) < 1e-7) break;
        if (x < t) lo = u; else hi = u;
        u = 0.5 * (lo + hi);
    }
    return bez(u, y1, y2);
}

double spring_value(double t) {
    if (t >= 1.0) return 1.0;
    const double logv = std::log(std::min(0.5, std::max(0.001, kSpringOvershoot)));
    const double zeta = -logv / std::sqrt(3.14159265358979323846 * 3.14159265358979323846 + logv * logv);
    const double damped = kSpringDamped;
    const double natural = damped / std::sqrt(1.0 - zeta * zeta);
    auto raw = [&](double x) {
        return 1.0 - std::exp(-zeta * natural * x) *
                         (std::cos(damped * x) + ((zeta * natural) / damped) * std::sin(damped * x));
    };
    const double residual = 1.0 - raw(1.0);
    return raw(t) + residual * t * t * t;
}
} // namespace

int decimal_places(double num) {
    if (!std::isfinite(num)) return 0;
    char buf[64];
    std::snprintf(buf, sizeof(buf), "%.15g", num);
    std::string text(buf);
    int exponent = 0;
    const size_t epos = text.find_first_of("eE");
    std::string coeff = text;
    if (epos != std::string::npos) {
        exponent = std::atoi(text.c_str() + epos + 1);
        coeff = text.substr(0, epos);
    }
    const size_t dot = coeff.find('.');
    const int fraction = dot == std::string::npos ? 0 : int(coeff.size() - dot - 1);
    return std::clamp(fraction - exponent, 0, kMaxDecimals);
}

double ease_count(std::string_view easing, double t) {
    t = std::clamp(t, 0.0, 1.0);
    if (easing == "linear") return t;
    if (easing == "easeOut" || easing == "out_cubic" || easing.empty()) {
        return cubic_bezier(0.33, 1.0, 0.68, 1.0, t);
    }
    if (easing == "expo" || easing == "out_expo") {
        return t >= 1.0 ? 1.0 : (1.0 - std::pow(2.0, -10.0 * t)) / (1.0 - std::pow(2.0, -10.0));
    }
    if (easing == "spring" || easing == "spring_soft") return spring_value(t);
    if (easing == "ease") return cubic_bezier(0.25, 0.1, 0.25, 1.0, t);
    if (auto parsed = anim::parse_timing_function(std::string(easing))) return double(parsed->evaluate(float(t)));
    return cubic_bezier(0.33, 1.0, 0.68, 1.0, t);
}

std::string format_count(double value, const CountUpProps& props) {
    const int places = props.decimals >= 0 ? props.decimals
                                           : std::max(decimal_places(props.from), decimal_places(props.to));
    const ScaleInfo scale = scale_for(value, props, places);
    const SplitNumber parts = split_number(value, scale.digits, scale.size, props.decimals);
    std::string body;
    if (parts.negative) body += "-";
    body += group_digits(parts.int_part, props.separator);
    if (!parts.frac_part.empty()) {
        body += ".";
        body += parts.frac_part;
    }
    return props.prefix + body + scale.label + props.suffix;
}

double sample_count(const CountUpProps& props, float progress) {
    const double start = props.direction == "down" ? props.to : props.from;
    const double end = props.direction == "down" ? props.from : props.to;
    const double eased = ease_count(props.easing, std::clamp(double(progress), 0.0, 1.0));
    return start + (end - start) * eased;
}

void CountUpState::reset(const CountUpProps& props) {
    from = props.direction == "down" ? props.to : props.from;
    to = props.direction == "down" ? props.from : props.to;
    duration = std::max(0.0f, props.duration);
    delay = std::max(0.0f, props.delay);
    easing = props.easing;
    started = false;
    finished = false;
    timer_pending = false;
    start_time = 0.0;
    value.set(from);
}

bool CountUpState::advance_seconds(double elapsed, const CountUpProps& props) {
    if (elapsed < double(delay)) {
        value.set(from);
        finished = false;
        return false;
    }
    const double raw = duration > 0.0f ? (elapsed - double(delay)) / double(duration) : 1.0;
    const double u = std::clamp(raw, 0.0, 1.0);
    const double eased = ease_count(props.easing, u);
    value.set(from + (to - from) * eased);
    finished = raw >= 1.0;
    return finished;
}

namespace {
std::map<std::string, std::shared_ptr<CountUpState>, std::less<>> g_states;

struct Playback : std::enable_shared_from_this<Playback> {
    std::shared_ptr<CountUpState> state;
    Ui* ui = nullptr;
    CountUpProps props;
    bool scheduled = false;

    void schedule() {
        if (!ui || !ui->anim().live() || scheduled) return;
        scheduled = true;
        auto self = shared_from_this();
        const float period = kTickSeconds;
        ui->schedule_after(period, [self]() {
            self->scheduled = false;
            if (!self->ui || !self->ui->anim().live()) return;
            const double elapsed = self->ui->anim().now() - self->state->start_time;
            const bool done = self->state->advance_seconds(elapsed, self->props);
            if (done) {
                self->state->timer_pending = false;
                if (!self->state->end_fired && self->props.on_end) self->props.on_end();
                self->state->end_fired = true;
                return;
            }
            self->state->timer_pending = true;
            self->schedule();
        });
    }

    void start() {
        if (!ui || !ui->anim().live()) return;
        if (props.on_start) props.on_start();
        state->reset(props);
        state->started = true;
        state->finished = false;
        state->end_fired = false;
        state->start_time = ui->anim().now();
        state->timer_pending = true;
        schedule();
    }

    void replay() {
        if (!ui || !ui->anim().live()) return;
        if (state->timer_pending) return;
        if (props.on_start) props.on_start();
        state->reset(props);
        state->finished = false;
        state->end_fired = false;
        state->started = true;
        state->start_time = ui->anim().now();
        state->timer_pending = true;
        schedule();
    }
};
} // namespace

Element build(const CountUpProps& props, Ui* ui) {
    const Theme& th = Theme::current();
    const Color color = shadersurface::resolve_color(props.color, th.fg);
    Element el = text("");
    el.text_size(std::max(kMinTextSize, props.size))
        .font_weight(props.bold ? FontWeight::Bold : FontWeight::Regular)
        .text_color(color)
        .text_selectable(false)
        .text_wrap(TextWrap::NoWrap)
        .line_clamp(1);
    if (props.value >= 0.0) {
        el.text_value(format_count(props.value, props));
        return el;
    }
    auto& state = g_states[props.name];
    if (!state) state = std::make_shared<CountUpState>();
    if (!state->auto_started) {
        state->reset(props);
        state->auto_started = true;
    }
    el.text_value(format_count(state->value.get(), props));
    el.bind_text([state, props]() { return format_count(state->value.get(), props); }, {&state->value});
    if (!ui || !ui->anim().live() || !props.start_when || !props.auto_play) return el;
    auto play = std::make_shared<Playback>();
    play->state = state;
    play->ui = ui;
    play->props = props;
    if (!state->started) {
        play->start();
    } else if (!state->finished && !state->timer_pending) {
        state->timer_pending = true;
        state->start_time = ui->anim().now();
        play->schedule();
    }
    if (props.replay_on_hover) {
        el.on_hover_enter([play]() { play->replay(); });
    }
    return el;
}

Element build(const CountUpProps& props, Ui& ui) { return build(props, &ui); }

} // namespace bamboo::countup
