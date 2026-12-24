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

#include <bamboo/anim/CssTimeline.hpp>

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdlib>

namespace bamboo::anim {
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

bool parse_percent(std::string_view text, float* out) {
    text = trim(text);
    if (text.empty() || text.back() != '%') return false;
    const std::string copy(text.substr(0, text.size() - 1));
    char* end = nullptr;
    const double v = std::strtod(copy.c_str(), &end);
    if (!end || *end != 0) return false;
    *out = std::clamp(float(v) / 100.0f, 0.0f, 1.0f);
    return true;
}

bool named_range(std::string_view name, float* start, float* end) {
    const std::string key = lower(name);
    if (key == "cover") { *start = 0.0f; *end = 1.0f; return true; }
    if (key == "contain") { *start = 0.25f; *end = 0.75f; return true; }
    if (key == "entry") { *start = 0.0f; *end = 0.5f; return true; }
    if (key == "exit") { *start = 0.5f; *end = 1.0f; return true; }
    if (key == "entry-crossing") { *start = 0.0f; *end = 0.25f; return true; }
    if (key == "exit-crossing") { *start = 0.75f; *end = 1.0f; return true; }
    return false;
}

const Node* nearest_scroll_container(const Frame& frame, NodeId id) {
    NodeId cur = id;
    while (cur != kInvalidNode && cur < frame.node_count()) {
        const Node& node = frame.node(cur);
        if (node.style.scroll.enabled) return &node;
        if (cur == frame.root()) break;
        cur = node.parent;
    }
    return nullptr;
}

} // namespace

std::optional<TimelineSpec> parse_animation_timeline(std::string_view text,
                                                     std::string* error,
                                                     std::vector<std::string>* warnings) {
    TimelineSpec spec;
    const std::string source = lower(trim(text));
    if (source.empty() || source == "auto" || source == "none") return spec;
    const auto fail = [&](std::string msg) -> std::optional<TimelineSpec> {
        if (error) *error = std::move(msg);
        return std::nullopt;
    };
    const size_t open = source.find('(');
    if (open == std::string::npos || source.back() != ')') {
        return fail("animation-timeline: expected scroll(...) or view(...)");
    }
    const std::string name(trim(source.substr(0, open)));
    const std::string_view inner =
        trim(std::string_view(source).substr(open + 1, source.size() - open - 2));
    if (name == "scroll") {
        spec.type = TimelineType::Scroll;
        for (const std::string_view token : split_ws(inner)) {
            const std::string t = lower(token);
            if (t == "nearest") spec.scroller = ScrollScroller::Nearest;
            else if (t == "root") spec.scroller = ScrollScroller::Root;
            else if (t == "self") spec.scroller = ScrollScroller::Self;
            else if (t == "block" || t == "y") spec.axis = ScrollAxis::Block;
            else if (t == "inline" || t == "x") spec.axis = ScrollAxis::Inline;
            else if (t == "auto") continue;
            else return fail("scroll(): unknown token '" + t + "'");
        }
        return spec;
    }
    if (name == "view") {
        spec.type = TimelineType::View;
        for (const std::string_view token : split_ws(inner)) {
            const std::string t = lower(token);
            if (t == "block" || t == "y") spec.axis = ScrollAxis::Block;
            else if (t == "inline" || t == "x") spec.axis = ScrollAxis::Inline;
            else if (t == "auto") continue;
            else return fail("view(): unknown token '" + t + "'");
        }
        return spec;
    }
    if (warnings) warnings->push_back("animation-timeline '" + name + "' is not supported; using time");
    return spec;
}

std::string timeline_to_css(const TimelineSpec& timeline) {
    switch (timeline.type) {
    case TimelineType::Time: return "auto";
    case TimelineType::Scroll: {
        std::string out = "scroll(";
        out += timeline.scroller == ScrollScroller::Root ? "root"
               : (timeline.scroller == ScrollScroller::Self ? "self" : "nearest");
        out += timeline.axis == ScrollAxis::Inline ? " inline)" : " block)";
        return out;
    }
    case TimelineType::View:
        return timeline.axis == ScrollAxis::Inline ? "view(inline)" : "view(block)";
    }
    return "auto";
}

std::optional<std::pair<float, float>> parse_animation_range(
    std::string_view text, std::string* error, std::vector<std::string>* warnings) {
    const std::string source = lower(trim(text));
    if (source.empty() || source == "normal") return std::pair<float, float>{0.0f, 1.0f};
    const auto tokens = split_ws(source);
    auto fail = [&](std::string msg) -> std::optional<std::pair<float, float>> {
        if (error) *error = std::move(msg);
        return std::nullopt;
    };
    if (tokens.empty() || tokens.size() > 4)
        return fail("animation-range: expected at most two start/end range descriptors");
    float start = 0.0f, end = 1.0f;
    // Single keyword or percentage sets both endpoints as a named range.
    if (tokens.size() == 1) {
        if (named_range(tokens[0], &start, &end)) return std::pair<float, float>{start, end};
        if (parse_percent(tokens[0], &start)) return std::pair<float, float>{start, 1.0f};
        return fail("animation-range: unknown range '" + std::string(tokens[0]) + "'");
    }
    // Parse tokens sequentially: optional name followed by percentage, twice.
    size_t i = 0;
    auto parse_descriptor = [&](float* value, float default_name_value,
                                bool is_end) -> bool {
        if (i >= tokens.size()) return false;
        if (float named_start = 0.0f, named_end = 0.0f;
            named_range(tokens[i], &named_start, &named_end)) {
            *value = is_end ? named_end : named_start;
            ++i;
            if (i < tokens.size()) {
                if (float p = 0.0f; parse_percent(tokens[i], &p)) {
                    *value = p;
                    ++i;
                }
            }
            return true;
        }
        if (float p = 0.0f; parse_percent(tokens[i], &p)) {
            *value = p;
            ++i;
            return true;
        }
        (void)default_name_value;
        return false;
    };
    if (!parse_descriptor(&start, 0.0f, false)) {
        return fail("animation-range: invalid start range token");
    }
    if (i < tokens.size()) {
        if (!parse_descriptor(&end, 1.0f, true)) {
            return fail("animation-range: invalid end range token");
        }
    }
    if (start > end) std::swap(start, end);
    (void)warnings;
    return std::pair<float, float>{start, end};
}

bool resolve_css_timeline_progress(const Frame& frame, NodeId id,
                                   const TimelineSpec& timeline, float range_start,
                                   float range_end, float* progress) {
    if (timeline.type == TimelineType::Time || !progress) return false;
    if (id >= frame.node_count()) return false;
    const Node& node = frame.node(id);
    const Node* scroller = nullptr;
    if (timeline.scroller == ScrollScroller::Self) {
        scroller = node.style.scroll.enabled ? &node : nearest_scroll_container(frame, id);
    } else if (timeline.scroller == ScrollScroller::Root) {
        NodeId cur = id;
        NodeId top = frame.root() != kInvalidNode ? frame.root() : 0;
        while (cur != kInvalidNode && cur < frame.node_count()) {
            const Node& n = frame.node(cur);
            if (n.style.scroll.enabled && n.parent == top) {
                scroller = &n;
                break;
            }
            if (cur == top) break;
            cur = n.parent;
        }
        if (!scroller) {
            const Node& root = frame.node(top);
            if (root.style.scroll.enabled) scroller = &root;
            else {
                for (NodeId c = 0; c < frame.node_count(); ++c) {
                    if (frame.node(c).style.scroll.enabled &&
                        frame.node(c).parent == top) {
                        scroller = &frame.node(c);
                        break;
                    }
                }
            }
        }
    } else {
        scroller = nearest_scroll_container(frame, id);
    }

    float raw = 0.0f;
    if (timeline.type == TimelineType::View) {
        if (!scroller) return false;
        const float view_h = scroller->rect.h > 1.0f ? scroller->rect.h : 1.0f;
        const float view_w = scroller->rect.w > 1.0f ? scroller->rect.w : 1.0f;
        if (timeline.axis == ScrollAxis::Inline) {
            const float progress =
                (scroller->rect.x + scroller->rect.w - node.rect.x) /
                std::max(1.0f, view_w + node.rect.w);
            raw = progress;
        } else {
            const float progress =
                (scroller->rect.y + scroller->rect.h - node.rect.y) /
                std::max(1.0f, view_h + node.rect.h);
            raw = progress;
        }
    } else {
        if (!scroller) return false;
        if (timeline.axis == ScrollAxis::Inline) {
            raw = scroller->scroll_max_x > 0.01f
                      ? scroller->scroll_offset_x / scroller->scroll_max_x
                      : 0.0f;
        } else {
            raw = scroller->scroll_max > 0.01f ? scroller->scroll_offset / scroller->scroll_max
                                               : 0.0f;
        }
    }
    raw = std::clamp(raw, 0.0f, 1.0f);
    const float span = range_end - range_start;
    float local = span > 1e-5f ? (raw - range_start) / span : (raw >= range_end ? 1.0f : 0.0f);
    *progress = std::clamp(local, 0.0f, 1.0f);
    return true;
}

std::optional<TimelineSpec> parse_timeline_json(std::string_view token,
                                                std::string* error,
                                                std::vector<std::string>* warnings) {
    const std::string_view trimmed = trim(token);
    if (trimmed.empty() || trimmed == "null") return TimelineSpec{};
    if (trimmed.front() == '"') {
        const size_t end = trimmed.find('"', 1);
        if (end == std::string_view::npos) {
            if (error) *error = "timeline: unterminated string";
            return std::nullopt;
        }
        return parse_animation_timeline(trimmed.substr(1, end - 1), error, warnings);
    }
    if (trimmed.front() != '{') {
        if (error) *error = "timeline: expected string or object";
        return std::nullopt;
    }
    // Minimal key lookup over the flat timeline object.
    auto field = [&](std::string_view key) -> std::string_view {
        const size_t pos = trimmed.find(key);
        if (pos == std::string_view::npos) return {};
        const size_t colon = trimmed.find(':', pos + key.size());
        if (colon == std::string_view::npos) return {};
        size_t start = colon + 1;
        while (start < trimmed.size() &&
               std::isspace(static_cast<unsigned char>(trimmed[start]))) ++start;
        if (start < trimmed.size() && trimmed[start] == '"') {
            const size_t end = trimmed.find('"', start + 1);
            if (end == std::string_view::npos) return {};
            return trimmed.substr(start + 1, end - start - 1);
        }
        size_t end = start;
        while (end < trimmed.size() && trimmed[end] != ',' && trimmed[end] != '}') ++end;
        return trim(trimmed.substr(start, end - start));
    };
    TimelineSpec spec;
    const std::string type = lower(field("type"));
    if (type == "scroll") spec.type = TimelineType::Scroll;
    else if (type == "view") spec.type = TimelineType::View;
    else if (type == "time" || type.empty()) spec.type = TimelineType::Time;
    else {
        if (error) *error = "timeline: unknown type '" + type + "'";
        return std::nullopt;
    }
    const std::string scroller = lower(field("scroller"));
    if (scroller == "root") spec.scroller = ScrollScroller::Root;
    else if (scroller == "self") spec.scroller = ScrollScroller::Self;
    const std::string axis = lower(field("axis"));
    if (axis == "inline" || axis == "x") spec.axis = ScrollAxis::Inline;
    (void)warnings;
    return spec;
}

} // namespace bamboo::anim
