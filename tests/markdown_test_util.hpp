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
#include <bamboo/bamboo.hpp>
#include <bamboo/components/markdown/MarkdownApi.hpp>

#include "input/input.hpp"
#include "layout/layout.hpp"

#include <cstdio>
#include <cstdlib>
#include <functional>
#include <map>
#include <set>
#include <string>
#include <vector>

namespace mdtest {

inline int g_failures = 0;

inline void check(bool ok, const char* what) {
    if (!ok) {
        ++g_failures;
        std::printf("FAIL: %s\n", what);
    }
}

struct TestUi final : bamboo::Ui {
    bamboo::Theme theme_value = bamboo::Theme::dark();
    bamboo::ComponentRegistry registry;
    int repaints = 0;
    float scroll_y = 0.0f;
    std::string clipboard;
    uint64_t next_timer = 1;
    std::map<uint64_t, std::function<void()>> timers;
    std::vector<std::pair<std::string, float>> scroll_sets;
    bool accept_scroll_into_view = false;
    std::vector<std::string> scroll_into_view_calls;

    bamboo::Theme& theme() override { return theme_value; }
    bamboo::ComponentRegistry& components() override { return registry; }
    float scale() const override { return 1.0f; }
    float width() const override { return 760.0f; }
    float height() const override { return 2400.0f; }
    void request_repaint() override { ++repaints; }
    float scroll_offset(std::string_view) override { return scroll_y; }
    void set_scroll_offset(std::string_view key, float y) override {
        scroll_y = y;
        scroll_sets.emplace_back(std::string(key), y);
        ++repaints;
    }
    bool scroll_into_view(std::string_view key, float) override {
        scroll_into_view_calls.emplace_back(key);
        return accept_scroll_into_view;
    }
    uint64_t schedule_after(float, std::function<void()> callback) override {
        const uint64_t id = next_timer++;
        timers[id] = std::move(callback);
        return id;
    }
    void cancel_scheduled(uint64_t id) override { timers.erase(id); }
    void run_scheduled() {
        auto pending = std::move(timers);
        timers.clear();
        for (auto& entry : pending) {
            if (entry.second) entry.second();
        }
    }
    void set_clipboard_text(const std::string& text) override { clipboard = text; }
    void show_overlay(std::string, const bamboo::Props&, float, float) override {}
    void hide_overlay() override {}
};

inline bamboo::NodeId first_text(const bamboo::Frame& frame, bamboo::NodeId id) {
    if (frame.node(id).kind == bamboo::NodeKind::Text) return id;
    for (const bamboo::NodeId child : frame.node(id).children) {
        if (const bamboo::NodeId found = first_text(frame, child);
            found != bamboo::kInvalidNode) {
            return found;
        }
    }
    return bamboo::kInvalidNode;
}

inline void gather_text(const bamboo::Frame& frame, bamboo::NodeId id, std::string& out) {
    const bamboo::Node& node = frame.node(id);
    if (node.kind == bamboo::NodeKind::Text) {
        out += node.text;
        out += '\n';
    }
    for (const bamboo::NodeId child : node.children) gather_text(frame, child, out);
}

inline int count_kind(const bamboo::Frame& frame, bamboo::NodeId id, bamboo::NodeKind kind) {
    int n = frame.node(id).kind == kind ? 1 : 0;
    for (const bamboo::NodeId child : frame.node(id).children) n += count_kind(frame, child, kind);
    return n;
}

inline int count_svg_icons(const bamboo::Frame& frame, bamboo::NodeId id) {
    int n = frame.node(id).icon_svg.empty() ? 0 : 1;
    for (const bamboo::NodeId child : frame.node(id).children) {
        n += count_svg_icons(frame, child);
    }
    return n;
}

inline bool contains(const std::string& haystack, std::string_view needle) {
    return haystack.find(needle) != std::string::npos;
}

inline std::string raw_slice(std::string_view source, bamboo::markdown::SourceRange r) {
    if (r.begin > r.end || r.end > source.size()) return {};
    return std::string(source.substr(r.begin, r.end - r.begin));
}

inline void collect_blocks(const std::vector<bamboo::markdown::Block>& blocks,
                           std::vector<const bamboo::markdown::Block*>& out) {
    for (const auto& b : blocks) {
        out.push_back(&b);
        collect_blocks(b.children, out);
    }
}

} // namespace mdtest
