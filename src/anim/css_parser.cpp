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

#include <bamboo/anim/CssParser.hpp>

#include <bamboo/anim/CssAnimation.hpp>
#include <bamboo/anim/CssProperties.hpp>
#include <bamboo/anim/CssTimeline.hpp>
#include <bamboo/anim/Timing.hpp>

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <optional>
#include <set>
#include <sstream>
#include <utility>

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

std::string strip_comments(std::string_view css) {
    std::string out;
    out.reserve(css.size());
    bool in_comment = false;
    for (size_t i = 0; i < css.size(); ++i) {
        if (!in_comment && i + 1 < css.size() && css[i] == '/' && css[i + 1] == '*') {
            in_comment = true;
            out.push_back(' ');
            ++i;
            continue;
        }
        if (in_comment && i + 1 < css.size() && css[i] == '*' && css[i + 1] == '/') {
            in_comment = false;
            ++i;
            continue;
        }
        if (!in_comment) out.push_back(css[i]);
    }
    return out;
}

std::string format_number(double value, int precision = 6) {
    char buffer[64];
    std::snprintf(buffer, sizeof(buffer), "%.*g", precision, value);
    return std::string(buffer);
}

std::string format_float_css(float value) {
    char buffer[64];
    std::snprintf(buffer, sizeof(buffer), "%.6g", double(value));
    std::string out(buffer);
    if (out == "-0") out = "0";
    return out;
}

std::string color_to_css(const Color& c) {
    char buffer[16];
    if (c.a == 255) std::snprintf(buffer, sizeof(buffer), "#%02x%02x%02x", c.r, c.g, c.b);
    else std::snprintf(buffer, sizeof(buffer), "#%02x%02x%02x%02x", c.r, c.g, c.b, c.a);
    return std::string(buffer);
}

std::string transform_to_css(const TransformValue& value) {
    std::string out;
    const auto append_space = [&out]() {
        if (!out.empty()) out += ' ';
    };
    for (const TransformOp& op : value.ops) {
        append_space();
        switch (op.kind) {
        case TransformOp::Kind::Translate: {
            const std::string x = format_float_css(op.x) + (op.x_percent ? "%" : "px");
            const std::string y = format_float_css(op.y) + (op.y_percent ? "%" : "px");
            out += "translate(" + x + ", " + y + ")";
            break;
        }
        case TransformOp::Kind::Scale:
            out += "scale(" + format_float_css(op.x) + ", " + format_float_css(op.y) + ")";
            break;
        case TransformOp::Kind::Rotate:
            out += "rotate(" + format_float_css(op.x) + "deg)";
            break;
        case TransformOp::Kind::Skew:
            out += "skew(" + format_float_css(op.x) + "deg, " + format_float_css(op.y) + "deg)";
            break;
        case TransformOp::Kind::Matrix:
            out += "matrix(" + format_float_css(op.a) + ", " + format_float_css(op.b) + ", " +
                   format_float_css(op.c) + ", " + format_float_css(op.d) + ", " +
                   format_float_css(op.e) + ", " + format_float_css(op.f) + ")";
            break;
        case TransformOp::Kind::TranslateZ:
            out += "translateZ(" + format_float_css(op.x) + "px)";
            break;
        case TransformOp::Kind::RotateX:
            out += "rotateX(" + format_float_css(op.x) + "deg)";
            break;
        case TransformOp::Kind::RotateY:
            out += "rotateY(" + format_float_css(op.x) + "deg)";
            break;
        case TransformOp::Kind::RotateZ:
            out += "rotateZ(" + format_float_css(op.x) + "deg)";
            break;
        case TransformOp::Kind::ScaleZ:
            out += "scaleZ(" + format_float_css(op.x) + ")";
            break;
        case TransformOp::Kind::Perspective:
            out += "perspective(" + format_float_css(op.x) + "px)";
            break;
        case TransformOp::Kind::Matrix3d: {
            out += "matrix3d(";
            for (int k = 0; k < 16; ++k) {
                if (k) out += ", ";
                out += format_float_css(op.m[k]);
            }
            out += ")";
            break;
        }
        }
    }
    return out.empty() ? "none" : out;
}

std::string shadow_to_css(const ShadowStack& stack) {
    if (stack.count <= 0) return "none";
    std::string out;
    for (int i = 0; i < stack.count; ++i) {
        if (i) out += ", ";
        const ShadowLayer& layer = stack.layers[i];
        out += format_float_css(layer.dx) + "px " + format_float_css(layer.dy) + "px " +
               format_float_css(layer.blur) + "px " + format_float_css(layer.spread) + "px " +
               color_to_css(layer.color);
    }
    return out;
}

std::string value_to_css(CssProperty property, const CssValue& value) {
    switch (value.kind) {
    case CssValueKind::Number: return format_float_css(value.number);
    case CssValueKind::Color: return color_to_css(value.color);
    case CssValueKind::Radius:
        return format_float_css(value.radius.tl) + "px " +
               format_float_css(value.radius.tr) + "px " +
               format_float_css(value.radius.br) + "px " +
               format_float_css(value.radius.bl) + "px";
    case CssValueKind::Shadow: return shadow_to_css(value.shadows);
    case CssValueKind::Transform: return transform_to_css(value.transform);
    case CssValueKind::Blur: return "blur(" + format_float_css(value.blur) + "px)";
    case CssValueKind::Length:
        if (value.length.unit == CssLength::Unit::Auto) return "auto";
        return format_float_css(value.length.value) +
               (value.length.unit == CssLength::Unit::Percent ? "%" : "px");
    case CssValueKind::Filter: return filter_list_to_css(value.filter);
    case CssValueKind::ClipPath: return clip_path_to_css(value.clip_path);
    case CssValueKind::Gradient: return gradient_to_css(value.gradient);
    }
    (void)property;
    return "";
}

std::string json_escape(std::string_view text) {
    std::string out;
    out.reserve(text.size() + 8);
    for (const char c : text) {
        switch (c) {
        case '"': out += "\\\""; break;
        case '\\': out += "\\\\"; break;
        case '\n': out += "\\n"; break;
        case '\r': out += "\\r"; break;
        case '\t': out += "\\t"; break;
        default:
            if (static_cast<unsigned char>(c) < 0x20) {
                char buffer[8];
                std::snprintf(buffer, sizeof(buffer), "\\u%04x", unsigned(c));
                out += buffer;
            } else {
                out.push_back(c);
            }
        }
    }
    return out;
}

struct CssKeyframeBlock {
    float offset = 0.0f;
    std::string label; // canonical selector: from, to or percentage
    std::map<std::string, std::string> declarations; // property -> JSON value literal
    std::string timing; // canonical CSS timing function, empty if none
};

struct ExtractedCss {
    std::map<std::string, std::string> keyframes; // name -> body
    std::vector<std::string> keyframe_order;
    std::string rest; // CSS without @keyframes blocks (rules)
};

ExtractedCss extract_keyframes(std::string_view css) {
    ExtractedCss out;
    std::string rest;
    size_t i = 0;
    while (i < css.size()) {
        // Find the next @keyframes at-rule (case-insensitive).
        size_t at = std::string_view::npos;
        for (size_t j = i; j + 10 <= css.size(); ++j) {
            if (css[j] == '@' && lower(css.substr(j, 10)) == "@keyframes") {
                at = j;
                break;
            }
        }
        if (at == std::string_view::npos) {
            rest.append(css.substr(i));
            break;
        }
        // Only treat it as a top-level at-rule (preceded by whitespace/start).
        if (at > 0 && !std::isspace(static_cast<unsigned char>(css[at - 1])) &&
            css[at - 1] != '}' && css[at - 1] != ';') {
            rest.append(css.substr(i, at + 10 - i));
            i = at + 10;
            continue;
        }
        rest.append(css.substr(i, at - i));
        size_t pos = at + 10;
        while (pos < css.size() && std::isspace(static_cast<unsigned char>(css[pos]))) ++pos;
        const size_t name_start = pos;
        while (pos < css.size() && !std::isspace(static_cast<unsigned char>(css[pos])) &&
               css[pos] != '{') {
            ++pos;
        }
        const std::string name(css.substr(name_start, pos - name_start));
        while (pos < css.size() && css[pos] != '{') ++pos;
        if (pos >= css.size()) break;
        const size_t body_start = pos + 1;
        int depth = 1;
        ++pos;
        while (pos < css.size() && depth > 0) {
            if (css[pos] == '{') ++depth;
            else if (css[pos] == '}') --depth;
            ++pos;
        }
        const size_t body_end = pos > body_start ? pos - 1 : body_start;
        if (!name.empty()) {
            if (!out.keyframes.count(name)) out.keyframe_order.push_back(name);
            out.keyframes[name] = std::string(css.substr(body_start, body_end - body_start));
        }
        i = pos;
    }
    out.rest = std::move(rest);
    return out;
}

bool parse_percent_selector(std::string_view token, float* offset, std::string* label) {
    const std::string low = lower(trim(token));
    if (low == "from") {
        *offset = 0.0f;
        *label = "from";
        return true;
    }
    if (low == "to") {
        *offset = 1.0f;
        *label = "to";
        return true;
    }
    if (!low.empty() && low.back() == '%') {
        char* end = nullptr;
        const double value = std::strtod(low.substr(0, low.size() - 1).c_str(), &end);
        if (!end || *end != 0 || !std::isfinite(value) || value < 0.0 || value > 100.0) {
            return false;
        }
        *offset = float(value / 100.0);
        *label = format_number(value, 4) + "%";
        return true;
    }
    return false;
}

struct ParsedRule {
    std::string selector;
    std::map<std::string, std::string> declarations;
};

std::vector<ParsedRule> parse_rules(std::string_view css) {
    std::vector<ParsedRule> rules;
    size_t i = 0;
    while (i < css.size()) {
        while (i < css.size() && std::isspace(static_cast<unsigned char>(css[i]))) ++i;
        if (i >= css.size()) break;
        if (css[i] == '@') {
            // Skip other at-rules up to ';' or matching '}'.
            int depth = 0;
            while (i < css.size()) {
                if (css[i] == '{') ++depth;
                else if (css[i] == '}') {
                    if (depth == 0) break;
                    --depth;
                    if (depth == 0) {
                        ++i;
                        break;
                    }
                } else if (css[i] == ';' && depth == 0) {
                    ++i;
                    break;
                }
                ++i;
            }
            continue;
        }
        const size_t open = css.find('{', i);
        if (open == std::string_view::npos) break;
        const size_t close = css.find('}', open + 1);
        if (close == std::string_view::npos) break;
        ParsedRule rule;
        rule.selector = std::string(trim(css.substr(i, open - i)));
        const std::string_view body = css.substr(open + 1, close - open - 1);
        for (const std::string_view decl : split_top_level(body, ';')) {
            if (decl.empty()) continue;
            const size_t colon = decl.find(':');
            if (colon == std::string_view::npos) continue;
            const std::string name = lower(trim(decl.substr(0, colon)));
            const std::string value(trim(decl.substr(colon + 1)));
            rule.declarations[name] = value;
        }
        rules.push_back(std::move(rule));
        i = close + 1;
    }
    return rules;
}

bool parse_duration_list(std::string_view text, std::vector<double>* out,
                          bool allow_negative = false) {
    out->clear();
    for (const std::string_view token : split_top_level(text, ',')) {
        const auto time = parse_css_time_ms(token);
        if (!time || (!allow_negative && *time < 0.0)) return false;
        out->push_back(*time);
    }
    return !out->empty();
}

bool declarations_have_animation(const std::map<std::string, std::string>& decls) {
    for (const auto& [key, value] : decls) {
        (void)value;
        if (key == "animation" || key == "animation-name" || key == "animation-duration" ||
            key == "animation-timing-function" || key == "animation-delay" ||
            key == "animation-iteration-count" || key == "animation-direction" ||
            key == "animation-fill-mode" || key == "animation-play-state" ||
            key == "animation-composition" || key == "animation-timeline" ||
            key == "animation-range") {
            return true;
        }
    }
    return false;
}

} // namespace

CssParseResult css_to_clip_json(std::string_view css, const CssParseOptions& options) {
    CssParseResult result;
    const auto fail = [&](std::string message) {
        result.ok = false;
        result.error = std::move(message);
        return result;
    };
    const std::string cleaned = strip_comments(css);
    const ExtractedCss extracted = extract_keyframes(cleaned);
    if (extracted.keyframes.empty()) return fail("no @keyframes block found in CSS");

    // Pick the animation declaration: explicit options.animation wins,
    // otherwise the first CSS rule that carries animation longhands/shorthand.
    std::string animation_text(trim(options.animation));
    std::map<std::string, std::string> rule_extra;
    if (animation_text.empty()) {
        const std::vector<ParsedRule> rules = parse_rules(extracted.rest);
        for (const ParsedRule& rule : rules) {
            if (!declarations_have_animation(rule.declarations)) continue;
            std::string rebuilt;
            for (const auto& [name, value] : rule.declarations) {
                if (name == "animation" || name.rfind("animation-", 0) == 0) {
                    rebuilt += name + ": " + value + ";";
                }
            }
            auto extra = rule.declarations.find("interpolate-size");
            if (extra != rule.declarations.end()) rule_extra["interpolate-size"] = extra->second;
            animation_text = rebuilt;
            break;
        }
    }
    if (animation_text.empty()) {
        return fail("no animation declaration found in CSS (and options.animation is empty)");
    }

    AnimationSpec spec;
    std::string animation_name;
    std::string chosen_keyframes;
    bool timing_set = false, delay_set = false, duration_set = false, iteration_set = false;
    bool direction_set = false, fill_set = false, play_set = false, composition_set = false;
    bool has_any_spec_field = false;

    if (animation_text.find(':') == std::string::npos) {
        // Shorthand list: split comma-separated animations at top level.
        const std::vector<std::string_view> items = split_top_level(animation_text, ',');
        bool parsed_any = false;
        for (const std::string_view item : items) {
            std::string name;
            std::string error;
            const auto parsed = parse_animation_shorthand(item, &name, &error, &result.warnings);
            if (!parsed) return fail("animation shorthand: " + error);
            if (name.empty()) {
                if (chosen_keyframes.empty() && !extracted.keyframe_order.empty()) {
                    animation_name = extracted.keyframe_order.front();
                }
            } else {
                animation_name = name;
            }
            if (options.keyframes_name.empty() || animation_name == options.keyframes_name ||
                animation_name.empty()) {
                spec = *parsed;
                parsed_any = true;
                has_any_spec_field = true;
                break;
            }
        }
        if (!parsed_any) {
            const std::vector<std::string_view> again = split_top_level(animation_text, ',');
            if (!again.empty()) {
                std::string name;
                const auto parsed = parse_animation_shorthand(again.front(), &name);
                if (parsed) {
                    spec = *parsed;
                    animation_name = name;
                    has_any_spec_field = true;
                }
            }
        }
    } else {
        // Longhand declarations: collect then cycle lists like CSS.
        std::map<std::string, std::string> decls;
        for (const std::string_view decl : split_top_level(animation_text, ';')) {
            if (decl.empty()) continue;
            const size_t colon = decl.find(':');
            if (colon == std::string_view::npos) continue;
            decls[lower(trim(decl.substr(0, colon)))] = std::string(trim(decl.substr(colon + 1)));
        }
        if (decls.count("animation")) {
            std::string name;
            std::string error;
            const auto parsed = parse_animation_shorthand(decls["animation"], &name, &error,
                                                          &result.warnings);
            if (!parsed) return fail("animation shorthand: " + error);
            spec = *parsed;
            animation_name = name;
            has_any_spec_field = true;
            if (decls.count("animation-timeline")) {
                std::string tl_error;
                auto tl = parse_animation_timeline(decls["animation-timeline"], &tl_error,
                                                   &result.warnings);
                if (!tl) return fail("animation-timeline: " + tl_error);
                spec.timeline = *tl;
            }
            if (decls.count("animation-range")) {
                std::string range_error;
                auto range = parse_animation_range(decls["animation-range"], &range_error,
                                                   &result.warnings);
                if (!range) return fail("animation-range: " + range_error);
                spec.range_start = range->first;
                spec.range_end = range->second;
            }
            if (const auto it = rule_extra.find("interpolate-size");
                it != rule_extra.end() && lower(it->second) == "allow-keywords") {
                spec.allow_keywords = true;
            }
        } else {
            std::vector<std::string> names;
            if (decls.count("animation-name")) {
                for (const std::string_view token : split_top_level(decls["animation-name"], ',')) {
                    names.emplace_back(token);
                }
            }
            if (names.empty()) names.emplace_back("");
            const std::string wanted = options.keyframes_name;
            size_t selected = 0;
            for (size_t i = 0; i < names.size(); ++i) {
                if (!wanted.empty() && names[i] == wanted) {
                    selected = i;
                    break;
                }
                if (wanted.empty() && extracted.keyframes.count(names[i])) {
                    selected = i;
                    break;
                }
            }
            if (!names[selected].empty()) animation_name = names[selected];
            if (decls.count("animation-duration")) {
                std::vector<double> durations;
                if (!parse_duration_list(decls["animation-duration"], &durations)) {
                    return fail("animation-duration: invalid time list");
                }
                spec.duration_ms = durations[selected % durations.size()];
                duration_set = true;
                has_any_spec_field = true;
            }
            if (decls.count("animation-delay")) {
                std::vector<double> delays;
                if (!parse_duration_list(decls["animation-delay"], &delays, true)) {
                    return fail("animation-delay: invalid time list");
                }
                spec.delay_ms = delays[selected % delays.size()];
                delay_set = true;
                has_any_spec_field = true;
            }
            if (decls.count("animation-timing-function")) {
                const auto tokens = split_top_level(decls["animation-timing-function"], ',');
                if (tokens.empty()) return fail("animation-timing-function is empty");
                std::string error;
                const auto timing =
                    parse_timing_function(tokens[selected % tokens.size()], &error);
                if (!timing) return fail("animation-timing-function: " + error);
                spec.timing = *timing;
                timing_set = true;
                has_any_spec_field = true;
            }
            if (decls.count("animation-iteration-count")) {
                const auto tokens = split_top_level(decls["animation-iteration-count"], ',');
                if (tokens.empty()) return fail("animation-iteration-count is empty");
                const std::string token = lower(tokens[selected % tokens.size()]);
                if (token == "infinite") {
                    spec.infinite = true;
                } else {
                    char* end = nullptr;
                    const double count = std::strtod(token.c_str(), &end);
                    if (!end || *end != 0 || !std::isfinite(count) || count < 0.0) {
                        return fail("animation-iteration-count: invalid value '" + token + "'");
                    }
                    spec.iterations = count;
                    spec.infinite = false;
                }
                iteration_set = true;
                has_any_spec_field = true;
            }
            if (decls.count("animation-direction")) {
                const auto tokens = split_top_level(decls["animation-direction"], ',');
                if (tokens.empty()) return fail("animation-direction is empty");
                const auto value = parse_animation_direction(lower(tokens[selected % tokens.size()]));
                if (!value) return fail("animation-direction: unknown value");
                spec.direction = *value;
                direction_set = true;
                has_any_spec_field = true;
            }
            if (decls.count("animation-fill-mode")) {
                const auto tokens = split_top_level(decls["animation-fill-mode"], ',');
                if (tokens.empty()) return fail("animation-fill-mode is empty");
                const auto value = parse_fill_mode(lower(tokens[selected % tokens.size()]));
                if (!value) return fail("animation-fill-mode: unknown value");
                spec.fill = *value;
                fill_set = true;
                has_any_spec_field = true;
            }
            if (decls.count("animation-play-state")) {
                const auto tokens = split_top_level(decls["animation-play-state"], ',');
                if (tokens.empty()) return fail("animation-play-state is empty");
                const auto value = parse_play_state(lower(tokens[selected % tokens.size()]));
                if (!value) return fail("animation-play-state: unknown value");
                spec.play_state = *value;
                play_set = true;
                has_any_spec_field = true;
            }
            if (decls.count("animation-composition")) {
                const auto tokens = split_top_level(decls["animation-composition"], ',');
                if (tokens.empty()) return fail("animation-composition is empty");
                const auto value = parse_composition(lower(tokens[selected % tokens.size()]));
                if (!value) return fail("animation-composition: unknown value");
                spec.composition = *value;
                composition_set = true;
                has_any_spec_field = true;
            }
            if (decls.count("animation-timeline")) {
                const auto tokens = split_top_level(decls["animation-timeline"], ',');
                if (tokens.empty()) return fail("animation-timeline is empty");
                std::string tl_error;
                auto tl = parse_animation_timeline(tokens[selected % tokens.size()], &tl_error,
                                                   &result.warnings);
                if (!tl) return fail("animation-timeline: " + tl_error);
                spec.timeline = *tl;
                has_any_spec_field = true;
            }
            if (decls.count("animation-range")) {
                const auto tokens = split_top_level(decls["animation-range"], ',');
                if (tokens.empty()) return fail("animation-range is empty");
                std::string range_error;
                auto range = parse_animation_range(tokens[selected % tokens.size()], &range_error,
                                                   &result.warnings);
                if (!range) return fail("animation-range: " + range_error);
                spec.range_start = range->first;
                spec.range_end = range->second;
                has_any_spec_field = true;
            }
            if (const auto it = rule_extra.find("interpolate-size");
                it != rule_extra.end() && lower(it->second) == "allow-keywords") {
                spec.allow_keywords = true;
            }
            if (!names[selected].empty()) has_any_spec_field = true;
        }
        (void)timing_set; (void)delay_set; (void)duration_set; (void)iteration_set;
        (void)direction_set; (void)fill_set; (void)play_set; (void)composition_set;
    }
    if (!has_any_spec_field) {
        return fail("animation declaration did not specify an animation");
    }

    if (!options.keyframes_name.empty()) {
        chosen_keyframes = options.keyframes_name;
        if (!extracted.keyframes.count(chosen_keyframes)) {
            return fail("@keyframes '" + chosen_keyframes + "' not found in CSS");
        }
    } else if (!extracted.keyframes.count(animation_name)) {
        // Fall back to the first block, warning that the declared name differs.
        if (extracted.keyframe_order.empty()) return fail("no @keyframes blocks");
        if (!animation_name.empty()) {
            result.warnings.push_back("animation references @keyframes '" + animation_name +
                                      "' but CSS defines '" + extracted.keyframe_order.front() +
                                      "'; using the defined block");
        }
        chosen_keyframes = extracted.keyframe_order.front();
    } else {
        chosen_keyframes = animation_name;
    }
    result.keyframes_name = chosen_keyframes;
    result.animation_name = animation_name.empty() ? chosen_keyframes : animation_name;

    // Parse the keyframe body into offset-keyed declarations.
    const std::string& body = extracted.keyframes.at(chosen_keyframes);
    std::map<float, CssKeyframeBlock> blocks;
    size_t pos = 0;
    while (pos < body.size()) {
        while (pos < body.size() && std::isspace(static_cast<unsigned char>(body[pos]))) ++pos;
        if (pos >= body.size()) break;
        const size_t open = body.find('{', pos);
        if (open == std::string::npos) break;
        const size_t close = body.find('}', open + 1);
        if (close == std::string::npos) break;
        const std::string_view selectors_text = trim(std::string_view(body).substr(pos, open - pos));
        const std::string_view declarations = std::string_view(body).substr(open + 1, close - open - 1);
        pos = close + 1;
        if (selectors_text.empty()) continue;

        std::optional<TimingFunction> block_timing;
        std::map<std::string, std::string> block_decls;
        for (const std::string_view decl : split_top_level(declarations, ';')) {
            if (decl.empty()) continue;
            const size_t colon = decl.find(':');
            if (colon == std::string_view::npos) continue;
            const std::string prop_name = lower(trim(decl.substr(0, colon)));
            const std::string_view raw_value = trim(decl.substr(colon + 1));
            if (prop_name == "animation-timing-function") {
                std::string timing_error;
                const auto timing = parse_timing_function(raw_value, &timing_error);
                if (!timing) {
                    result.warnings.push_back("@keyframes " + chosen_keyframes + ": " +
                                              timing_error + "; skipped");
                    continue;
                }
                block_timing = timing;
                continue;
            }
            if (prop_name == "animation-name" || prop_name == "animation-duration" ||
                prop_name.rfind("-webkit-", 0) == 0 || prop_name.rfind("-moz-", 0) == 0) {
                result.warnings.push_back("@keyframes " + chosen_keyframes + ": property '" +
                                          prop_name + "' is not supported in keyframes; skipped");
                continue;
            }
            std::string decl_name = prop_name;
            if ((prop_name == "background" || prop_name == "background-image") &&
                lower(raw_value).find("gradient(") != std::string::npos) {
                decl_name = "background-image";
            }
            std::string value_error;
            std::vector<std::string> value_warnings;
            auto parsed_decls = parse_css_declaration(
                decl_name, std::string(raw_value), &value_error, &value_warnings);
            for (const std::string& warning : value_warnings) {
                result.warnings.push_back("@keyframes " + chosen_keyframes + ": " + warning);
            }
            if (!parsed_decls) {
                result.warnings.push_back("@keyframes " + chosen_keyframes + ": property '" +
                                          prop_name + "' skipped: " + value_error);
                continue;
            }
            for (const CssDeclaration& decl : *parsed_decls) {
                if (decl.property == CssProperty::T) continue;
                const std::string canonical = value_to_css(decl.property, decl.value);
                const std::string out_name = css_property_name(decl.property);
                if (decl.value.kind == CssValueKind::Number) {
                    block_decls[out_name] = format_number(decl.value.number, 7);
                } else {
                    block_decls[out_name] = "\"" + json_escape(canonical) + "\"";
                }
            }
        }
        for (const std::string_view selector : split_top_level(selectors_text, ',')) {
            float offset = 0.0f;
            std::string label;
            if (!parse_percent_selector(selector, &offset, &label)) {
                result.warnings.push_back("@keyframes " + chosen_keyframes +
                                          ": unsupported keyframe selector '" +
                                          std::string(selector) + "'; block skipped");
                continue;
            }
            auto& block = blocks[offset];
            block.offset = offset;
            if (block.label.empty()) block.label = label;
            for (const auto& [name, value] : block_decls) block.declarations[name] = value;
            if (block_timing) block.timing = block_timing->to_css();
        }
    }
    // Drop empty blocks and canonicalize labels.
    for (auto it = blocks.begin(); it != blocks.end();) {
        if (it->second.declarations.empty()) it = blocks.erase(it);
        else ++it;
    }
    if (blocks.empty()) {
        return fail("@keyframes '" + chosen_keyframes +
                    "' has no supported animatable declarations");
    }

    // Build the schema v2 document.
    std::string scope = options.scope;
    std::string id = options.id;
    auto sanitize_name = [](std::string_view raw) {
        std::string out;
        for (const char c : raw) {
            if (std::isalnum(static_cast<unsigned char>(c))) {
                out.push_back(char(std::tolower(static_cast<unsigned char>(c))));
            } else if (!out.empty() && out.back() != '_') {
                out.push_back('_');
            }
        }
        if (out.empty()) out = "css_clip";
        return out;
    };
    if (id.empty()) {
        if (scope.empty()) scope = "global";
        id = scope + "/" + (options.role.empty() ? std::string("css") : options.role) + "/" +
             sanitize_name(chosen_keyframes);
    }
    if (scope.empty()) {
        const size_t slash = id.find('/');
        scope = slash == std::string::npos ? std::string("global") : id.substr(0, slash);
    }
    std::string target = options.target;
    if (target.empty()) target = scope == "global" ? "*" : scope;
    std::string role = options.role.empty() ? "css" : options.role;
    std::string description = options.description;
    if (description.empty()) {
        description = "Converted from CSS @keyframes " + chosen_keyframes + ".";
    }

    std::ostringstream out;
    out << "{\n";
    out << "  \"schema\": 2,\n";
    out << "  \"id\": \"" << json_escape(id) << "\",\n";
    out << "  \"scope\": \"" << json_escape(scope) << "\",\n";
    out << "  \"target\": \"" << json_escape(target) << "\",\n";
    out << "  \"role\": \"" << json_escape(role) << "\",\n";
    out << "  \"trigger\": \"" << json_escape(options.trigger) << "\",\n";
    out << "  \"description\": \"" << json_escape(description) << "\",\n";
    if (!options.inspiration.empty()) {
        out << "  \"inspiration\": \"" << json_escape(options.inspiration) << "\",\n";
    }
    if (spec.infinite) out << "  \"loop\": true,\n";
    out << "  \"keyframes\": {\n";
    size_t block_index = 0;
    for (const auto& [offset, block] : blocks) {
        (void)offset;
        out << "    \"" << json_escape(block.label) << "\": {\n";
        size_t decl_index = 0;
        for (const auto& [name, json_value] : block.declarations) {
            out << "      \"" << json_escape(name) << "\": " << json_value;
            const bool last = decl_index + 1 == block.declarations.size() &&
                              block.timing.empty();
            if (!last) out << ",";
            out << "\n";
            ++decl_index;
        }
        if (!block.timing.empty()) {
            out << "      \"animation-timing-function\": \"" << json_escape(block.timing) << "\"\n";
        }
        out << "    }";
        ++block_index;
        if (block_index < blocks.size()) out << ",";
        out << "\n";
    }
    out << "  },\n";
    out << "  \"animation\": {\n";
    out << "    \"duration_ms\": " << format_number(spec.duration_ms, 9) << ",\n";
    out << "    \"delay_ms\": " << format_number(spec.delay_ms, 9) << ",\n";
    out << "    \"timing_function\": \"" << json_escape(spec.timing.to_css()) << "\",\n";
    if (spec.infinite) out << "    \"iteration_count\": \"infinite\",\n";
    else out << "    \"iteration_count\": " << format_number(spec.iterations, 9) << ",\n";
    out << "    \"direction\": \"" << animation_direction_name(spec.direction) << "\",\n";
    out << "    \"fill_mode\": \"" << fill_mode_name(spec.fill) << "\",\n";
    out << "    \"play_state\": \"" << play_state_name(spec.play_state) << "\",\n";
    out << "    \"composition\": \"" << composition_name(spec.composition) << "\"";
    if (spec.timeline.type != TimelineType::Time) {
        out << ",\n    \"timeline\": \"" << json_escape(timeline_to_css(spec.timeline)) << "\"";
    }
    if (spec.range_start > 0.0f || spec.range_end < 1.0f) {
        char range_buf[64];
        std::snprintf(range_buf, sizeof(range_buf), "%.4g%% %.4g%%",
                      double(spec.range_start) * 100.0, double(spec.range_end) * 100.0);
        out << ",\n    \"range\": \"" << json_escape(range_buf) << "\"";
    }
    if (spec.allow_keywords) out << ",\n    \"interpolate_size\": true";
    out << "\n";
    out << "  }\n";
    out << "}\n";

    result.json = out.str();
    result.ok = true;
    return result;
}

} // namespace bamboo::anim
