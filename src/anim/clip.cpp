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

#include <bamboo/anim/AnimClip.hpp>

#include <bamboo/anim/CssAnimation.hpp>
#include <bamboo/anim/CssProperties.hpp>
#include <bamboo/anim/CssTimeline.hpp>
#include <bamboo/anim/Timing.hpp>

#include "../json/json.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <map>
#include <string>
#include <utility>
#include <vector>

namespace bamboo::anim {

namespace {

using json::Value;

float clamp01(float u) { return u < 0.0f ? 0.0f : (u > 1.0f ? 1.0f : u); }

// Legacy v1 easings share the evaluator with CSS timing functions. Any unknown
// name falls back to identity, as the historical clip baker always did.
float ease_value(std::string_view name, float u) {
    if (const auto easing = parse_easing_name(name)) return evaluate_easing(*easing, u);
    return clamp01(u);
}

std::string lower(std::string_view text) {
    std::string out(text);
    std::transform(out.begin(), out.end(), out.begin(),
                   [](unsigned char c) { return char(std::tolower(c)); });
    return out;
}

bool known_trigger(std::string_view trigger) {
    return trigger == "hover" || trigger == "press" || trigger == "click" ||
           trigger == "toggle" || trigger == "loop" || trigger == "enter" ||
           trigger == "exit" || trigger == "state" || trigger == "manual";
}

std::string string_field(const Value& object, std::string_view key) {
    const Value* value = object.get(key);
    return value && value->kind == Value::Kind::String ? value->string : std::string{};
}

double number_field(const Value& object, std::string_view key, double fallback) {
    const Value* value = object.get(key);
    return value && value->kind == Value::Kind::Number ? value->number : fallback;
}

bool bool_field(const Value& object, std::string_view key, bool fallback) {
    const Value* value = object.get(key);
    return value && value->kind == Value::Kind::Bool ? value->boolean : fallback;
}

float frame_value(const Value& value) {
    return value.kind == Value::Kind::Number ? float(value.number) : 0.0f;
}

std::optional<Clip> failure(std::string* error, std::string message) {
    if (error) *error = std::move(message);
    return std::nullopt;
}

std::string format_number(double value) {
    char buffer[64];
    std::snprintf(buffer, sizeof(buffer), "%.9g", value);
    return std::string(buffer);
}

struct Key {
    double at = 0.0; // milliseconds
    std::string ease{};
    std::map<std::string, float, std::less<>> values{};
};

// Sparse keys become the same dense table a dense clip ships with: same
// sampling path, same determinism, one runtime. duration_override_ms stretches
// the authored key timeline without changing its shape.
bool bake_keys(Clip& clip, const Value& keys, double duration_override_ms,
               std::string* error) {
    std::vector<Key> parsed;
    parsed.reserve(keys.array.size());
    for (const Value& entry : keys.array) {
        if (entry.kind != Value::Kind::Object) {
            if (error) *error = "every key must be an object";
            return false;
        }
        Key key;
        key.at = number_field(entry, "at", 0.0);
        key.ease = string_field(entry, "ease");
        const Value* values = entry.get("values");
        if (!values || values->kind != Value::Kind::Object) {
            if (error) *error = "every key needs a \"values\" object";
            return false;
        }
        for (const auto& [name, value] : values->object) key.values[name] = frame_value(value);
        parsed.push_back(std::move(key));
    }
    if (parsed.empty()) {
        if (error) *error = "keys is empty";
        return false;
    }
    std::sort(parsed.begin(), parsed.end(),
              [](const Key& a, const Key& b) { return a.at < b.at; });

    const double key_span = parsed.back().at;
    if (key_span <= 0.0) {
        if (error) *error = "the last key must be after 0 ms";
        return false;
    }

    const double duration_ms =
        duration_override_ms > 0.0 ? duration_override_ms : key_span;
    const double key_scale = duration_ms / key_span;
    if (key_scale != 1.0) {
        for (Key& key : parsed) key.at *= key_scale;
    }

    const double seconds = duration_ms / 1000.0;
    const int count = std::max(2, int(std::lround(seconds * double(clip.tick_rate))) + 1);

    std::map<std::string, std::vector<float>, std::less<>> tables;
    for (const Key& key : parsed) {
        for (const auto& [name, unused] : key.values) tables.emplace(name, std::vector<float>());
    }

    for (auto& [name, frames] : tables) {
        frames.resize(size_t(count), 0.0f);
        for (int i = 0; i < count; ++i) {
            const double at = duration_ms * double(i) / double(count - 1);

            size_t next = 1;
            while (next < parsed.size() && parsed[next].at < at) ++next;
            if (next >= parsed.size()) {
                frames[size_t(i)] =
                    parsed.back().values.count(name) ? parsed.back().values.at(name) : 0.0f;
                continue;
            }

            const Key& from = parsed[next - 1];
            const Key& to = parsed[next];
            const double span = to.at - from.at;
            const float u = span > 0.0 ? float((at - from.at) / span) : 1.0f;
            const float eased = ease_value(to.ease, u);
            const float start = from.values.count(name) ? from.values.at(name) : 0.0f;
            const float end = to.values.count(name) ? to.values.at(name) : 0.0f;
            frames[size_t(i)] = start + (end - start) * eased;
        }
    }

    for (auto& [name, frames] : tables) {
        clip.channels.push_back(Channel{name, std::move(frames)});
    }
    clip.duration = float(count - 1) / float(clip.tick_rate);
    return true;
}

bool parse_time_field(const Value& value, double* out_ms, std::string* error,
                      std::string_view field) {
    if (value.kind == Value::Kind::Number) {
        if (!std::isfinite(value.number)) {
            if (error) *error = std::string(field) + " must be finite";
            return false;
        }
        *out_ms = value.number;
        return true;
    }
    if (value.kind == Value::Kind::String) {
        const auto time = parse_css_time_ms(value.string);
        if (!time) {
            if (error) *error = std::string(field) + ": invalid CSS time '" + value.string + "'";
            return false;
        }
        *out_ms = *time;
        return true;
    }
    if (error) *error = std::string(field) + " must be a number of milliseconds or a CSS time";
    return false;
}

bool parse_animation_spec(const Value& animation, AnimationSpec* out, std::string* error) {
    if (animation.kind == Value::Kind::String) {
        std::string shorthand_error;
        const auto spec = parse_animation_shorthand(animation.string, nullptr, &shorthand_error);
        if (!spec) {
            if (error) *error = "animation shorthand: " + shorthand_error;
            return false;
        }
        *out = *spec;
        return true;
    }
    if (animation.kind != Value::Kind::Object) {
        if (error) *error = "\"animation\" must be an object or a shorthand string";
        return false;
    }
    for (const auto& [key, value] : animation.object) {
        (void)value;
        if (key != "duration_ms" && key != "duration" && key != "delay_ms" &&
            key != "delay" && key != "timing_function" && key != "easing" &&
            key != "iteration_count" && key != "direction" && key != "fill_mode" &&
            key != "fill" && key != "play_state" && key != "composition" &&
            key != "timeline" && key != "animation_timeline" && key != "range" &&
            key != "animation_range" && key != "interpolate_size" &&
            key != "allow_keywords") {
            if (error) *error = "unknown animation field \"" + key + "\"";
            return false;
        }
    }
    if (const Value* value = animation.get("duration_ms")) {
        if (!parse_time_field(*value, &out->duration_ms, error, "animation.duration_ms")) return false;
    } else if (const Value* value2 = animation.get("duration")) {
        if (!parse_time_field(*value2, &out->duration_ms, error, "animation.duration")) return false;
    }
    if (out->duration_ms < 0.0) {
        if (error) *error = "animation duration must be zero or positive";
        return false;
    }
    if (const Value* value = animation.get("delay_ms")) {
        if (!parse_time_field(*value, &out->delay_ms, error, "animation.delay_ms")) return false;
    } else if (const Value* value2 = animation.get("delay")) {
        if (!parse_time_field(*value2, &out->delay_ms, error, "animation.delay")) return false;
    }
    if (const Value* value = animation.get("timing_function")) {
        if (value->kind != Value::Kind::String) {
            if (error) *error = "animation.timing_function must be a string";
            return false;
        }
        std::string timing_error;
        const auto timing = parse_timing_function(value->string, &timing_error);
        if (!timing) {
            if (error) *error = "animation.timing_function: " + timing_error;
            return false;
        }
        out->timing = *timing;
    } else if (const Value* value2 = animation.get("easing")) {
        if (value2->kind != Value::Kind::String) {
            if (error) *error = "animation.easing must be a string";
            return false;
        }
        std::string timing_error;
        const auto timing = parse_timing_function(value2->string, &timing_error);
        if (!timing) {
            if (error) *error = "animation.easing: " + timing_error;
            return false;
        }
        out->timing = *timing;
    }
    if (const Value* value = animation.get("iteration_count")) {
        if (value->kind == Value::Kind::Number) {
            if (!std::isfinite(value->number) || value->number < 0.0) {
                if (error) *error = "animation.iteration_count must be non-negative";
                return false;
            }
            out->iterations = value->number;
            out->infinite = false;
        } else if (value->kind == Value::Kind::String && value->string == "infinite") {
            out->infinite = true;
        } else {
            if (error) *error = "animation.iteration_count must be a number or \"infinite\"";
            return false;
        }
    }
    const auto parse_enum_string = [&](std::string_view field, const Value* value,
                                       auto parser, auto& target) -> bool {
        if (!value) return true;
        if (value->kind != Value::Kind::String) {
            if (error) *error = "animation." + std::string(field) + " must be a string";
            return false;
        }
        const auto parsed = parser(value->string);
        if (!parsed) {
            if (error) *error = "animation." + std::string(field) + ": unknown value '" +
                                value->string + "'";
            return false;
        }
        target = *parsed;
        return true;
    };
    if (!parse_enum_string("direction", animation.get("direction"),
                           parse_animation_direction, out->direction)) return false;
    if (const Value* fill = animation.get("fill_mode")) {
        if (!parse_enum_string("fill_mode", fill, parse_fill_mode, out->fill)) return false;
    } else if (const Value* fill2 = animation.get("fill")) {
        if (!parse_enum_string("fill", fill2, parse_fill_mode, out->fill)) return false;
    }
    if (!parse_enum_string("play_state", animation.get("play_state"),
                           parse_play_state, out->play_state)) return false;
    if (!parse_enum_string("composition", animation.get("composition"),
                           parse_composition, out->composition)) return false;
    const Value* timeline = animation.get("timeline");
    if (!timeline) timeline = animation.get("animation_timeline");
    if (timeline) {
        if (timeline->kind == Value::Kind::String) {
            std::string timeline_error;
            auto parsed = parse_animation_timeline(timeline->string, &timeline_error);
            if (!parsed) {
                if (error) *error = "animation.timeline: " + timeline_error;
                return false;
            }
            out->timeline = *parsed;
        } else if (timeline->kind == Value::Kind::Object) {
            TimelineSpec spec;
            const std::string type = lower(string_field(*timeline, "type"));
            if (type == "scroll") spec.type = TimelineType::Scroll;
            else if (type == "view") spec.type = TimelineType::View;
            else if (type.empty() || type == "time") spec.type = TimelineType::Time;
            else {
                if (error) *error = "animation.timeline: unknown type '" + type + "'";
                return false;
            }
            const std::string scroller = lower(string_field(*timeline, "scroller"));
            if (scroller == "root") spec.scroller = ScrollScroller::Root;
            else if (scroller == "self") spec.scroller = ScrollScroller::Self;
            else if (scroller == "nearest" || scroller.empty()) spec.scroller = ScrollScroller::Nearest;
            else {
                if (error) *error = "animation.timeline: unknown scroller '" + scroller + "'";
                return false;
            }
            const std::string axis = lower(string_field(*timeline, "axis"));
            if (axis == "inline" || axis == "x") spec.axis = ScrollAxis::Inline;
            out->timeline = spec;
        } else {
            if (error) *error = "animation.timeline must be a string or object";
            return false;
        }
    }
    const Value* range = animation.get("range");
    if (!range) range = animation.get("animation_range");
    if (range) {
        if (range->kind != Value::Kind::String) {
            if (error) *error = "animation.range must be a string";
            return false;
        }
        std::string range_error;
        auto parsed = parse_animation_range(range->string, &range_error);
        if (!parsed) {
            if (error) *error = "animation.range: " + range_error;
            return false;
        }
        out->range_start = parsed->first;
        out->range_end = parsed->second;
    }
    if (const Value* keywords = animation.get("interpolate_size")) {
        if (keywords->kind != Value::Kind::Bool) {
            if (error) *error = "animation.interpolate_size must be a boolean";
            return false;
        }
        if (keywords->boolean) out->allow_keywords = true;
    } else if (const Value* keywords2 = animation.get("allow_keywords")) {
        if (keywords2->kind == Value::Kind::Bool) out->allow_keywords = keywords2->boolean;
    }
    return true;
}

bool parse_keyframes_json(const Value& keyframes, std::vector<Keyframe>* out,
                          std::string* error) {
    if (keyframes.kind != Value::Kind::Object) {
        if (error) *error = "\"keyframes\" must be an object of selector -> declarations";
        return false;
    }
    if (keyframes.object.empty()) {
        if (error) *error = "\"keyframes\" is empty";
        return false;
    }
    std::vector<Keyframe> parsed;
    for (const auto& [selector_text, declarations] : keyframes.object) {
        if (declarations.kind != Value::Kind::Object) {
            if (error) *error = "keyframe \"" + selector_text + "\" must be an object";
            return false;
        }
        std::vector<float> offsets;
        size_t start = 0;
        const std::string selectors = selector_text;
        for (size_t i = 0; i <= selectors.size(); ++i) {
            if (i != selectors.size() && selectors[i] != ',') continue;
            std::string token = selectors.substr(start, i - start);
            start = i + 1;
            const size_t b = token.find_first_not_of(" \t\r\n");
            const size_t e = token.find_last_not_of(" \t\r\n");
            if (b == std::string::npos) {
                if (error) *error = "keyframes: empty selector in \"" + selector_text + "\"";
                return false;
            }
            token = token.substr(b, e - b + 1);
            std::string low = token;
            std::transform(low.begin(), low.end(), low.begin(),
                           [](unsigned char c) { return char(std::tolower(c)); });
            float offset = 0.0f;
            if (low == "from") {
                offset = 0.0f;
            } else if (low == "to") {
                offset = 1.0f;
            } else if (low.back() == '%') {
                char* end = nullptr;
                const double percent = std::strtod(low.substr(0, low.size() - 1).c_str(), &end);
                if (!end || *end != 0 || !std::isfinite(percent) || percent < 0.0 ||
                    percent > 100.0) {
                    if (error) *error = "keyframes: invalid selector '" + token + "'";
                    return false;
                }
                offset = float(percent / 100.0);
            } else {
                if (error) *error = "keyframes: selector must be from, to or a percentage: '" +
                                    token + "'";
                return false;
            }
            offsets.push_back(offset);
        }
        Keyframe block;
        for (const auto& [property_name, value] : declarations.object) {
            if (property_name == "animation-timing-function") {
                if (value.kind != Value::Kind::String) {
                    if (error) *error = "keyframe animation-timing-function must be a string";
                    return false;
                }
                std::string timing_error;
                const auto timing = parse_timing_function(value.string, &timing_error);
                if (!timing) {
                    if (error) *error = "keyframe " + selector_text + ": " + timing_error;
                    return false;
                }
                block.timing = *timing;
                continue;
            }
            std::string text;
            if (value.kind == Value::Kind::String) {
                text = value.string;
            } else if (value.kind == Value::Kind::Number) {
                text = format_number(value.number);
            } else {
                if (error) *error = "keyframes "" + selector_text + "": property '" +
                                    property_name + "' must be a string or number";
                return false;
            }
            std::string decl_name = property_name;
            const std::string low_name = lower(decl_name);
            if ((low_name == "background" || low_name == "background-image") &&
                lower(text).find("gradient(") != std::string::npos) {
                decl_name = "background-image";
            }
            std::string value_error;
            auto declarations = parse_css_declaration(decl_name, text, &value_error, nullptr);
            if (!declarations) {
                if (error) *error = "keyframes "" + selector_text + "": property '" +
                                    property_name + "': " + value_error;
                return false;
            }
            for (const CssDeclaration& decl : *declarations) {
                block.values[decl.property] = decl.value;
            }
        }
        if (block.values.empty()) {
            // A block with only a timing function or nothing animatable has no
            // effect; skip it instead of failing a structurally valid clip.
            continue;
        }
        for (const float offset : offsets) {
            Keyframe frame = block;
            frame.offset = offset;
            parsed.push_back(std::move(frame));
        }
    }
    if (parsed.empty()) {
        if (error) *error = "keyframes has no animatable declarations";
        return false;
    }
    std::stable_sort(parsed.begin(), parsed.end(),
                     [](const Keyframe& a, const Keyframe& b) { return a.offset < b.offset; });
    std::vector<Keyframe> merged;
    for (Keyframe& frame : parsed) {
        if (!merged.empty() && std::fabs(merged.back().offset - frame.offset) < 1e-6f) {
            for (auto& [property, value] : frame.values) {
                merged.back().values[property] = value;
            }
            if (frame.timing) merged.back().timing = frame.timing;
        } else {
            merged.push_back(std::move(frame));
        }
    }
    *out = std::move(merged);
    return true;
}

std::shared_ptr<const CssAnimationData> parse_css_animation(const Value& root,
                                                             std::string* error) {
    const Value* keyframes = root.get("keyframes");
    if (!keyframes) {
        if (error) *error = "schema 2 clip needs \"keyframes\"";
        return nullptr;
    }
    const Value* animation = root.get("animation");
    if (!animation) {
        if (error) *error = "schema 2 clip needs \"animation\" (object or shorthand string)";
        return nullptr;
    }
    auto data = std::make_shared<CssAnimationData>();
    if (!parse_keyframes_json(*keyframes, &data->keyframes, error)) return nullptr;
    if (!parse_animation_spec(*animation, &data->spec, error)) return nullptr;
    std::string valid_error;
    if (!data->valid(&valid_error)) {
        if (error) *error = valid_error;
        return nullptr;
    }
    return data;
}

} // namespace

float Channel::sample(float u) const {
    if (frames.empty()) return 0.0f;
    if (frames.size() == 1) return frames.front();
    u = clamp01(u);
    const float position = u * float(frames.size() - 1);
    const size_t index = size_t(position);
    if (index + 1 >= frames.size()) return frames.back();
    const float fraction = position - float(index);
    return frames[index] + (frames[index + 1] - frames[index]) * fraction;
}

std::optional<Clip> parse_clip(std::string_view text, std::string* error) {
    auto document = json::parse(text, error);
    if (!document) return std::nullopt;

    const Value& root = *document;
    if (root.kind != Value::Kind::Object) return failure(error, "clip must be a JSON object");

    Clip clip;
    clip.id = string_field(root, "id");
    clip.scope = string_field(root, "scope");
    clip.target = string_field(root, "target");
    clip.role = string_field(root, "role");
    clip.trigger = string_field(root, "trigger");
    clip.description = string_field(root, "description");
    clip.inspiration = string_field(root, "inspiration");
    clip.source = string_field(root, "source");
    clip.tick_rate = int(number_field(root, "tick_rate", 60.0));
    clip.paint_hz = float(number_field(root, "paint_hz", 0.0));
    clip.direct = bool_field(root, "direct", false);

    const int schema = int(std::lround(number_field(root, "schema", 1.0)));
    if (schema != 1 && schema != 2) {
        return failure(error, "unsupported \"schema\": " + std::to_string(schema));
    }
    const bool css_form = schema == 2 || root.get("keyframes") != nullptr;

    const bool has_duration = root.get("duration_ms") != nullptr;
    const double duration_ms = number_field(root, "duration_ms", 0.0);
    if (!css_form && has_duration && !(duration_ms > 0.0)) {
        return failure(error, "\"duration_ms\" must be a positive number of milliseconds");
    }

    if (clip.id.empty()) return failure(error, "\"id\" is required");
    const size_t slash = clip.id.find('/');
    if (slash == std::string::npos || slash == 0 || slash + 1 >= clip.id.size()) {
        return failure(error, "\"id\" must look like <scope>/<role>/<name>: " + clip.id);
    }
    if (clip.scope.empty()) {
        clip.scope = clip.id.substr(0, slash);
    } else if (clip.scope != clip.id.substr(0, slash)) {
        return failure(error, "\"scope\" must match the id prefix: " + clip.id);
    }
    if (clip.role.empty()) {
        const size_t end = clip.id.find('/', slash + 1);
        clip.role = clip.id.substr(slash + 1, end == std::string::npos ? end : end - slash - 1);
    }
    if (clip.target.empty()) clip.target = clip.scope == "global" ? "*" : clip.scope;
    if (clip.scope != "global" && clip.target != "*" && clip.target != clip.scope) {
        return failure(error, "a clip owned by \"" + clip.scope +
                                  "\" cannot target \"" + clip.target + "\"");
    }
    if (clip.tick_rate <= 0) return failure(error, "\"tick_rate\" must be positive");
    if (clip.paint_hz < 0.0f)
        return failure(error, "\"paint_hz\" must be zero or positive");
    if (!clip.trigger.empty() && !known_trigger(clip.trigger)) {
        return failure(error, "unknown \"trigger\": " + clip.trigger);
    }

    if (css_form) {
        if (schema != 2) {
            return failure(error, "\"keyframes\" requires \"schema\": 2");
        }
        clip.css = parse_css_animation(root, error);
        if (!clip.css) return std::nullopt;
        clip.duration = float(clip.css->spec.duration_ms / 1000.0);
        clip.loop = bool_field(root, "loop", clip.css->spec.infinite || clip.trigger == "loop");
        return clip;
    }

    clip.loop = bool_field(root, "loop", false);

    // Dense tables first, so a clip can ship its channels and still add keys.
    if (const Value* channels = root.get("channels")) {
        if (channels->kind != Value::Kind::Object) {
            return failure(error, "\"channels\" must be an object");
        }
        for (const auto& [name, spec] : channels->object) {
            if (spec.kind != Value::Kind::Object) {
                return failure(error, "channel \"" + name + "\" must be an object");
            }
            const Value* frames = spec.get("frames");
            if (!frames || frames->kind != Value::Kind::Array || frames->array.empty()) {
                return failure(error, "channel \"" + name + "\" needs a non-empty frames array");
            }
            Channel channel;
            channel.name = name;
            channel.frames.reserve(frames->array.size());
            for (const Value& frame : frames->array) channel.frames.push_back(frame_value(frame));
            clip.channels.push_back(std::move(channel));
        }
    }

    if (const Value* keys = root.get("keys")) {
        if (keys->kind != Value::Kind::Array) return failure(error, "\"keys\" must be an array");
        if (!bake_keys(clip, *keys, has_duration ? duration_ms : 0.0, error)) {
            return std::nullopt;
        }
    }

    if (clip.channels.empty()) return failure(error, "clip \"" + clip.id + "\" has no channels");

    if (has_duration) {
        clip.duration = float(duration_ms / 1000.0);
    }
    if (clip.duration <= 0.0f) {
        size_t longest = 0;
        for (const Channel& channel : clip.channels) longest = std::max(longest, channel.frames.size());
        if (longest < 2) return failure(error, "clip \"" + clip.id + "\" needs at least two frames");
        clip.duration = float(longest - 1) / float(clip.tick_rate);
    }
    if (clip.duration <= 0.0f) return failure(error, "clip \"" + clip.id + "\" has no duration");

    return clip;
}

} // namespace bamboo::anim
