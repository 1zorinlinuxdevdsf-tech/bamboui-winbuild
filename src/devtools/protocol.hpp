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

#pragma once
// Wire format shared by the app side and the devtools window.
//
// One message per line, fields separated by tabs, `key=value` pairs. Values
// escape tab, newline and backslash. The format is deliberately tiny: an
// inspector publishes the whole tree every few frames, so parsing must not
// allocate more than the snapshot it produces.

#include <cstdint>
#include <cstdlib>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace bamboo::devtools::protocol {

inline std::string escape(std::string_view text) {
    std::string out;
    out.reserve(text.size());
    for (const char c : text) {
        switch (c) {
            case '\\': out += "\\\\"; break;
            case '\t': out += "\\t"; break;
            case '\n': out += "\\n"; break;
            case '\r': out += "\\r"; break;
            default: out += c; break;
        }
    }
    return out;
}

inline std::string unescape(std::string_view text) {
    std::string out;
    out.reserve(text.size());
    for (size_t i = 0; i < text.size(); ++i) {
        if (text[i] != '\\' || i + 1 >= text.size()) {
            out += text[i];
            continue;
        }
        switch (text[++i]) {
            case 't': out += '\t'; break;
            case 'n': out += '\n'; break;
            case 'r': out += '\r'; break;
            case '\\': out += '\\'; break;
            default: out += text[i]; break;
        }
    }
    return out;
}

// Fields of one parsed line. Views point into the line that was parsed, so a
// Fields value is only valid while that string lives.
struct Fields {
    std::string_view type{};
    std::vector<std::pair<std::string_view, std::string_view>> pairs{};

    [[nodiscard]] std::string_view raw(std::string_view key) const {
        for (const auto& [k, v] : pairs) {
            if (k == key) return v;
        }
        return {};
    }
    [[nodiscard]] float number(std::string_view key, float fallback = 0.0f) const {
        const std::string_view value = raw(key);
        if (value.empty()) return fallback;
        return std::strtof(std::string(value).c_str(), nullptr);
    }
    [[nodiscard]] int integer(std::string_view key, int fallback = 0) const {
        const std::string_view value = raw(key);
        if (value.empty()) return fallback;
        return std::atoi(std::string(value).c_str());
    }
    [[nodiscard]] std::string text(std::string_view key) const { return unescape(raw(key)); }
};

inline Fields parse(std::string_view line) {
    Fields fields;
    size_t start = 0;
    bool first = true;
    while (start <= line.size()) {
        const size_t tab = line.find('\t', start);
        const std::string_view piece =
            line.substr(start, tab == std::string_view::npos ? std::string_view::npos : tab - start);
        if (first) {
            fields.type = piece;
            first = false;
        } else if (!piece.empty()) {
            const size_t equals = piece.find('=');
            if (equals != std::string_view::npos) {
                fields.pairs.emplace_back(piece.substr(0, equals), piece.substr(equals + 1));
            }
        }
        if (tab == std::string_view::npos) break;
        start = tab + 1;
    }
    return fields;
}

// One laid-out node, as the inspector sees it.
struct DevNode {
    int id = 0;
    int parent = 0;
    int kind = 0; // 0 container, 1 text
    int direction = 0;
    int shape = 0;
    float x = 0.0f;
    float y = 0.0f;
    float w = 0.0f;
    float h = 0.0f;
    float gap = 0.0f;
    float pad = 0.0f;
    // 1 when this node's rect extends past its parent's rect; overflow_px is
    // the largest excess on any side (layout overlay diagnostic).
    int overflow = 0;
    float overflow_px = 0.0f;
    std::string key{};
    std::string text{};
};

struct DevSnapshot {
    bool valid = false;
    uint64_t seq = 0;
    std::string title{};
    float w = 0.0f;
    float h = 0.0f;
    float scale = 1.0f;
    // Update that produced this frame: global / structural /
    // layout-incremental / paint(bindings) / manual.
    std::string update{};
    // What the picker is over and has selected in the app, or -1.
    int hover = -1;
    int selected = -1;
    // Whether the app-side layout-rect overlay is enabled.
    bool overlay = false;
    std::vector<DevNode> nodes{};
};

struct DevLog {
    int level = 1;
    std::string text{};
};

} // namespace bamboo::devtools::protocol
