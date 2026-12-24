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

#include <bamboo/anim/CssAnimation.hpp>

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdlib>
#include <set>

namespace bamboo::anim {

bool CssAnimationData::valid(std::string* error) const {
    if (keyframes.empty()) {
        if (error) *error = "keyframes is empty";
        return false;
    }
    if (!(spec.duration_ms >= 0.0) || !std::isfinite(spec.duration_ms)) {
        if (error) *error = "duration must be zero or positive";
        return false;
    }
    if (!std::isfinite(spec.delay_ms)) {
        if (error) *error = "delay must be finite";
        return false;
    }
    if (!spec.infinite && (!(spec.iterations >= 0.0) || !std::isfinite(spec.iterations))) {
        if (error) *error = "iteration_count must be non-negative or infinite";
        return false;
    }
    std::string timing_error;
    if (!spec.timing.valid(&timing_error)) {
        if (error) *error = timing_error;
        return false;
    }
    for (const Keyframe& frame : keyframes) {
        if (!std::isfinite(frame.offset) || frame.offset < 0.0f || frame.offset > 1.0f) {
            if (error) *error = "keyframe offset must be in [0, 1]";
            return false;
        }
        if (frame.timing && !frame.timing->valid(&timing_error)) {
            if (error) *error = timing_error;
            return false;
        }
        if (frame.values.empty()) {
            if (error) *error = "keyframe has no supported properties";
            return false;
        }
        for (const auto& [property, value] : frame.values) {
            if (css_property_kind(property) != value.kind) {
                if (error) *error = "keyframe property value kind mismatch for " +
                                    std::string(css_property_name(property));
                return false;
            }
        }
    }
    return true;
}

std::vector<CssProperty> CssAnimationData::properties() const {
    std::set<CssProperty> unique;
    for (const Keyframe& frame : keyframes) {
        for (const auto& [property, value] : frame.values) {
            (void)value;
            unique.insert(property);
        }
    }
    return std::vector<CssProperty>(unique.begin(), unique.end());
}

const char* animation_direction_name(AnimationDirection direction) {
    switch (direction) {
    case AnimationDirection::Normal: return "normal";
    case AnimationDirection::Reverse: return "reverse";
    case AnimationDirection::Alternate: return "alternate";
    case AnimationDirection::AlternateReverse: return "alternate-reverse";
    }
    return "normal";
}

const char* fill_mode_name(FillMode fill) {
    switch (fill) {
    case FillMode::None: return "none";
    case FillMode::Forwards: return "forwards";
    case FillMode::Backwards: return "backwards";
    case FillMode::Both: return "both";
    }
    return "none";
}

const char* play_state_name(PlayState state) {
    return state == PlayState::Paused ? "paused" : "running";
}

const char* composition_name(Composition composition) {
    switch (composition) {
    case Composition::Replace: return "replace";
    case Composition::Add: return "add";
    case Composition::Accumulate: return "accumulate";
    }
    return "replace";
}

std::optional<AnimationDirection> parse_animation_direction(std::string_view text) {
    if (text == "normal") return AnimationDirection::Normal;
    if (text == "reverse") return AnimationDirection::Reverse;
    if (text == "alternate") return AnimationDirection::Alternate;
    if (text == "alternate-reverse") return AnimationDirection::AlternateReverse;
    return std::nullopt;
}

std::optional<FillMode> parse_fill_mode(std::string_view text) {
    if (text == "none") return FillMode::None;
    if (text == "forwards") return FillMode::Forwards;
    if (text == "backwards") return FillMode::Backwards;
    if (text == "both") return FillMode::Both;
    return std::nullopt;
}

std::optional<PlayState> parse_play_state(std::string_view text) {
    if (text == "running") return PlayState::Running;
    if (text == "paused") return PlayState::Paused;
    return std::nullopt;
}

std::optional<Composition> parse_composition(std::string_view text) {
    if (text == "replace") return Composition::Replace;
    if (text == "add") return Composition::Add;
    if (text == "accumulate") return Composition::Accumulate;
    return std::nullopt;
}

namespace {

std::string_view trim_view(std::string_view text) {
    while (!text.empty() && std::isspace(static_cast<unsigned char>(text.front()))) {
        text.remove_prefix(1);
    }
    while (!text.empty() && std::isspace(static_cast<unsigned char>(text.back()))) {
        text.remove_suffix(1);
    }
    return text;
}

std::string lower_copy(std::string_view text) {
    std::string out(text);
    std::transform(out.begin(), out.end(), out.begin(),
                   [](unsigned char c) { return char(std::tolower(c)); });
    return out;
}

std::vector<std::string_view> split_ws_top(std::string_view text) {
    std::vector<std::string_view> out;
    size_t i = 0;
    while (i < text.size()) {
        while (i < text.size() && std::isspace(static_cast<unsigned char>(text[i]))) ++i;
        if (i >= text.size()) break;
        const size_t start = i;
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

bool looks_like_timing(std::string_view token) {
    const std::string low = lower_copy(token);
    if (low.rfind("cubic-bezier(", 0) == 0 || low.rfind("steps(", 0) == 0 ||
        low.rfind("linear(", 0) == 0) {
        return true;
    }
    return low == "linear" || low == "ease" || low == "ease-in" ||
           low == "ease-out" || low == "ease-in-out" || low == "step-start" ||
           low == "step-end" || parse_easing_name(low).has_value();
}

} // namespace

std::optional<double> parse_css_time_ms(std::string_view text) {
    const std::string low = lower_copy(trim_view(text));
    if (low.empty()) return std::nullopt;
    double factor = 1.0;
    size_t suffix = 0;
    if (low.size() >= 2 && low.substr(low.size() - 2) == "ms") {
        suffix = 2;
        factor = 1.0;
    } else if (low.back() == 's') {
        suffix = 1;
        factor = 1000.0;
    }
    const std::string number = low.substr(0, low.size() - suffix);
    if (number.empty()) return std::nullopt;
    char* end = nullptr;
    const double value = std::strtod(number.c_str(), &end);
    if (!end || *end != 0 || !std::isfinite(value)) return std::nullopt;
    if (suffix == 0 && std::fabs(value) > 1e-9) return std::nullopt;
    return value * factor;
}

std::optional<AnimationSpec> parse_animation_shorthand(std::string_view text,
                                                       std::string* name,
                                                       std::string* error,
                                                       std::vector<std::string>* warnings) {
    const auto fail = [&](std::string message) -> std::optional<AnimationSpec> {
        if (error) *error = std::move(message);
        return std::nullopt;
    };
    AnimationSpec spec;
    bool duration_set = false;
    bool delay_set = false;
    bool timing_set = false;
    bool iteration_set = false;
    bool direction_set = false;
    bool fill_set = false;
    bool state_set = false;
    bool composition_set = false;
    bool name_set = false;
    if (name) name->clear();
    const std::string_view source = trim_view(text);
    if (source.empty()) return fail("empty animation shorthand");
    for (const std::string_view token : split_ws_top(source)) {
        const std::string low = lower_copy(token);
        if (const auto time = parse_css_time_ms(low)) {
            if (!duration_set) {
                if (*time < 0.0) return fail("animation duration cannot be negative");
                spec.duration_ms = *time;
                duration_set = true;
            } else if (!delay_set) {
                spec.delay_ms = *time;
                delay_set = true;
            } else {
                return fail("animation shorthand has more than two time values");
            }
            continue;
        }
        if (!timing_set && looks_like_timing(low)) {
            std::string timing_error;
            const auto timing = parse_timing_function(token, &timing_error);
            if (!timing) return fail(timing_error);
            spec.timing = *timing;
            timing_set = true;
            continue;
        }
        if (!iteration_set) {
            if (low == "infinite") {
                spec.infinite = true;
                spec.iterations = 1.0;
                iteration_set = true;
                continue;
            }
            char* end = nullptr;
            const double count = std::strtod(low.c_str(), &end);
            if (end && *end == 0 && end != low.c_str() && std::isfinite(count)) {
                if (count < 0.0) return fail("animation iteration count cannot be negative");
                spec.iterations = count;
                spec.infinite = false;
                iteration_set = true;
                continue;
            }
        }
        if (!direction_set) {
            if (const auto direction = parse_animation_direction(low)) {
                spec.direction = *direction;
                direction_set = true;
                continue;
            }
        }
        if (!fill_set) {
            if (const auto fill = parse_fill_mode(low)) {
                spec.fill = *fill;
                fill_set = true;
                continue;
            }
        }
        if (!state_set) {
            if (const auto state = parse_play_state(low)) {
                spec.play_state = *state;
                state_set = true;
                continue;
            }
        }
        if (!composition_set) {
            if (const auto composition = parse_composition(low)) {
                spec.composition = *composition;
                composition_set = true;
                continue;
            }
        }
        if (!name_set) {
            if (name) *name = std::string(token);
            name_set = true;
            continue;
        }
        if (warnings) warnings->push_back("animation shorthand: ignored token '" + std::string(token) + "'");
    }
    return spec;
}

} // namespace bamboo::anim
