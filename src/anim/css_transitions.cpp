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

#include <bamboo/anim/CssTransitions.hpp>

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdlib>

namespace bamboo::anim {

namespace {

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

std::optional<double> parse_time_ms(std::string_view text) {
    const std::string low = lower(trim(text));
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

bool is_timing_token(std::string_view token) {
    const std::string low = lower(token);
    if (low.rfind("cubic-bezier(", 0) == 0 || low.rfind("steps(", 0) == 0 ||
        low.rfind("linear(", 0) == 0) {
        return true;
    }
    return low == "linear" || low == "ease" || low == "ease-in" ||
           low == "ease-out" || low == "ease-in-out" || low == "step-start" ||
           low == "step-end" || parse_easing_name(low).has_value();
}

} // namespace

std::vector<CssProperty> transition_animatable_properties() {
    return {CssProperty::Transform, CssProperty::Opacity,
            CssProperty::BackgroundColor, CssProperty::Color,
            CssProperty::BorderColor, CssProperty::BorderRadius,
            CssProperty::BoxShadow, CssProperty::Filter};
}

const TransitionSpec* find_transition_spec(const TransitionList& list, CssProperty property) {
    for (const TransitionSpec& spec : list.specs) {
        if (!spec.all && spec.property == property) return &spec;
    }
    for (const TransitionSpec& spec : list.specs) {
        if (spec.all) return &spec;
    }
    return nullptr;
}

double transition_total_ms(const TransitionList& list) {
    double total = 0.0;
    for (const TransitionSpec& spec : list.specs) {
        total = std::max(total, std::max(0.0, spec.delay_ms) + std::max(0.0, spec.duration_ms));
    }
    return total;
}

float transition_eased_progress(const TransitionSpec& spec, double elapsed_ms) {
    if (elapsed_ms < spec.delay_ms) return 0.0f;
    if (spec.duration_ms <= 0.0) return 1.0f;
    if (elapsed_ms >= spec.delay_ms + spec.duration_ms) return 1.0f;
    const float local = float((elapsed_ms - spec.delay_ms) / spec.duration_ms);
    return spec.timing.evaluate(std::clamp(local, 0.0f, 1.0f));
}

std::optional<TransitionList> parse_transition_shorthand(std::string_view css,
                                                         std::string* error,
                                                         std::vector<std::string>* warnings) {
    TransitionList out;
    const std::string_view source = trim(css);
    if (source.empty() || lower(source) == "none") return out;
    const auto fail = [&](std::string message) -> std::optional<TransitionList> {
        if (error) *error = std::move(message);
        return std::nullopt;
    };
    for (const std::string_view item : split_top_level(source, ',')) {
        if (item.empty()) return fail("empty transition item");
        TransitionSpec spec;
        spec.all = true;
        int times = 0;
        bool property_set = false;
        bool timing_set = false;
        bool skip_item = false;
        for (const std::string_view token : split_ws(item)) {
            const std::string low = lower(token);
            if (const auto time = parse_time_ms(low)) {
                if (times == 0) spec.duration_ms = *time;
                else if (times == 1) spec.delay_ms = *time;
                else return fail("transition has more than two time values");
                ++times;
                continue;
            }
            if (!property_set) {
                if (low == "all") {
                    spec.all = true;
                    spec.property = CssProperty::Opacity;
                    property_set = true;
                    continue;
                }
                if (const auto prop = parse_css_property(low)) {
                    if (*prop == CssProperty::T || *prop == CssProperty::OffsetX ||
                        *prop == CssProperty::OffsetY || *prop == CssProperty::Scale ||
                        *prop == CssProperty::BackdropFilter) {
                        if (warnings) warnings->push_back("transition-property '" + low +
                                                          "' is not transitionable; ignored");
                    } else {
                        spec.property = *prop;
                        spec.all = false;
                        property_set = true;
                        continue;
                    }
                }
            }
            if (!timing_set && is_timing_token(low)) {
                std::string timing_error;
                const auto timing = parse_timing_function(token, &timing_error);
                if (!timing) return fail("transition timing: " + timing_error);
                spec.timing = *timing;
                timing_set = true;
                continue;
            }
            if (const auto prop = parse_css_property(low)) {
                (void)prop;
                if (warnings) warnings->push_back("transition: unexpected token '" + low + "'");
                continue;
            }
            if (!property_set) {
                if (warnings) warnings->push_back("transition-property '" + low +
                                                  "' is not transitionable; ignored");
                property_set = true;
                skip_item = true;
                continue;
            }
            return fail("unknown transition token '" + std::string(token) + "'");
        }
        if (spec.duration_ms < 0.0) spec.duration_ms = 0.0;
        if (!property_set) spec.all = true;
        if (!skip_item) out.specs.push_back(spec);
    }
    return out;
}

std::optional<TransitionList> parse_transition_css(std::string_view css,
                                                   std::string* error,
                                                   std::vector<std::string>* warnings) {
    const std::string_view source = trim(css);
    if (source.empty() || lower(source) == "none") return TransitionList{};
    if (source.find(':') == std::string_view::npos) {
        return parse_transition_shorthand(source, error, warnings);
    }
    std::string prop_value, duration_value, timing_value, delay_value, shorthand_value;
    bool has_shorthand = false;
    for (const std::string_view decl : split_top_level(source, ';')) {
        if (decl.empty()) continue;
        const size_t colon = decl.find(':');
        if (colon == std::string_view::npos) {
            if (error) *error = "transition: expected 'property: value' declaration";
            return std::nullopt;
        }
        const std::string name = lower(trim(decl.substr(0, colon)));
        const std::string_view value = trim(decl.substr(colon + 1));
        if (name == "transition") {
            shorthand_value.assign(value);
            has_shorthand = true;
        } else if (name == "transition-property") {
            prop_value.assign(value);
        } else if (name == "transition-duration") {
            duration_value.assign(value);
        } else if (name == "transition-timing-function") {
            timing_value.assign(value);
        } else if (name == "transition-delay") {
            delay_value.assign(value);
        } else {
            if (warnings) warnings->push_back("transition: unknown property '" + name + "'");
        }
    }
    if (has_shorthand && prop_value.empty() && duration_value.empty() &&
        timing_value.empty() && delay_value.empty()) {
        return parse_transition_shorthand(shorthand_value, error, warnings);
    }
    if (prop_value.empty() && duration_value.empty() && timing_value.empty() &&
        delay_value.empty() && !has_shorthand) {
        if (error) *error = "transition: no transition declarations found";
        return std::nullopt;
    }

    struct PropertyEntry {
        CssProperty property = CssProperty::Opacity;
        bool all = false;
    };
    std::vector<PropertyEntry> properties;
    if (prop_value.empty()) {
        properties.push_back(PropertyEntry{CssProperty::Opacity, true});
    } else {
        for (const std::string_view token : split_top_level(prop_value, ',')) {
            const std::string low = lower(token);
            if (low == "all") {
                properties.push_back(PropertyEntry{CssProperty::Opacity, true});
                continue;
            }
            const auto prop = parse_css_property(low);
            if (!prop) {
                if (warnings) warnings->push_back("transition-property: unknown property '" + low +
                                                  "'; skipped");
                continue;
            }
            if (*prop == CssProperty::T || *prop == CssProperty::OffsetX ||
                *prop == CssProperty::OffsetY || *prop == CssProperty::Scale ||
                *prop == CssProperty::BackdropFilter) {
                if (warnings) warnings->push_back("transition-property: '" + low +
                                                  "' is not transitionable; skipped");
                continue;
            }
            properties.push_back(PropertyEntry{*prop, false});
        }
    }
    if (properties.empty()) properties.push_back(PropertyEntry{CssProperty::Opacity, true});

    std::vector<double> durations;
    if (duration_value.empty()) durations.push_back(0.0);
    else {
        for (const std::string_view token : split_top_level(duration_value, ',')) {
            const auto time = parse_time_ms(token);
            if (!time || *time < 0.0) {
                if (error) *error = "transition-duration: invalid time '" + std::string(token) + "'";
                return std::nullopt;
            }
            durations.push_back(*time);
        }
    }
    std::vector<double> delays;
    if (delay_value.empty()) delays.push_back(0.0);
    else {
        for (const std::string_view token : split_top_level(delay_value, ',')) {
            const auto time = parse_time_ms(token);
            if (!time) {
                if (error) *error = "transition-delay: invalid time '" + std::string(token) + "'";
                return std::nullopt;
            }
            delays.push_back(*time);
        }
    }
    std::vector<TimingFunction> timings;
    if (timing_value.empty()) timings.push_back(TimingFunction::ease());
    else {
        for (const std::string_view token : split_top_level(timing_value, ',')) {
            std::string timing_error;
            const auto timing = parse_timing_function(token, &timing_error);
            if (!timing) {
                if (error) *error = "transition-timing-function: " + timing_error;
                return std::nullopt;
            }
            timings.push_back(*timing);
        }
    }
    TransitionList out;
    for (size_t i = 0; i < properties.size(); ++i) {
        TransitionSpec spec;
        spec.property = properties[i].property;
        spec.all = properties[i].all;
        spec.duration_ms = durations[i % durations.size()];
        spec.delay_ms = delays[i % delays.size()];
        spec.timing = timings[i % timings.size()];
        out.specs.push_back(spec);
    }
    return out;
}

Style blend_transition_style(const Style& from, const Style& to,
                             const TransitionList& transitions, double elapsed_ms,
                             bool* done) {
    Style out = from;
    const std::vector<CssProperty> properties = transition_animatable_properties();
    bool all_done = true;
    for (const CssProperty property : properties) {
        const TransitionSpec* spec = find_transition_spec(transitions, property);
        if (!spec) {
            write_css_property(out, property, read_css_property(to, property));
            continue;
        }
        if (elapsed_ms < spec->delay_ms + std::max(0.0, spec->duration_ms)) all_done = false;
        const float progress = transition_eased_progress(*spec, elapsed_ms);
        const CssValue a = read_css_property(from, property);
        const CssValue b = read_css_property(to, property);
        const CssValue value = interpolate_css_value(property, a, b, progress);
        write_css_property(out, property, value);
    }
    if (done) *done = all_done;
    return out;
}

} // namespace bamboo::anim
