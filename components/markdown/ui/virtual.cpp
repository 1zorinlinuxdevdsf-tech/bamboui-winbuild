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

// Block virtualization. The first frame builds every block so the renderer
// measures their exact heights at the current width; a timer (0 s, after that
// frame is laid out) records the heights, and from then on only the blocks
// around the viewport are built, over spacers of the exact heights above and
// below. The core's virtualized-scroll hook rebuilds the window as the user
// scrolls. Nothing here runs unless ViewProps::virtualize is on.

#include "MarkdownUi.hpp"

#include <bamboo/components/text/TextApi.hpp>

#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <map>
#include <string>

namespace bamboo::markdown::ui {

namespace {

struct Cache {
    uint64_t hash = 0;
    float width = 0.0f;
    std::vector<float> heights;
};

std::map<std::string, Cache, std::less<>>& cache_map() {
    static std::map<std::string, Cache, std::less<>> cache;
    return cache;
}

uint32_t float_bits(float value) {
    uint32_t bits = 0;
    std::memcpy(&bits, &value, sizeof(bits));
    return bits;
}

} // namespace

uint64_t virtual_hash(std::string_view value) {
    uint64_t h = 0xCBF29CE484222325ull;
    for (char c : value) {
        h ^= uint8_t(c);
        h *= 0x100000001B3ull;
    }
    return h;
}

uint64_t virtual_style_hash(const Ctx& ctx) {
    std::string fingerprint;
    fingerprint.reserve(64);
    auto num = [&](uint32_t v) { fingerprint.append(reinterpret_cast<const char*>(&v), sizeof(v)); };
    num(float_bits(ctx.size));
    num(float_bits(ctx.line_height));
    num(float_bits(ctx.code_size));
    num(float_bits(ctx.code_line));
    num(float_bits(ctx.gap));
    num(float_bits(txt::api::text_scale()));
    fingerprint += ctx.family;
    fingerprint += '\x1f';
    fingerprint += ctx.code_family;
    fingerprint += '\x1f';
    fingerprint += ctx.props.typography.font_family.empty() ? "" : std::string_view(ctx.props.typography.font_family);
    return virtual_hash(fingerprint);
}

bool virtual_heights(const std::string& key, uint64_t hash, float width, size_t blocks,
                     std::vector<float>& out) {
    const auto it = cache_map().find(key);
    if (it == cache_map().end()) return false;
    if (it->second.hash != hash || it->second.width != width ||
        it->second.heights.size() != blocks) {
        return false;
    }
    out = it->second.heights;
    for (float h : out) {
        if (h <= 0.5f) return false;
    }
    return true;
}

void schedule_virtual_measure(Ui& ui, std::string key, std::string prefix, std::string scroll_key,
                              uint64_t hash, float width, size_t count) {
    const std::string flag = key + "#measuring";
    if (ui.state().get_int(flag, 0) != 0) return;
    ui.state().set_int(flag, 1);
    Ui* ui_ptr = &ui;
    ui.schedule_after(0.0f, [ui_ptr, key = std::move(key), prefix = std::move(prefix), scroll_key,
                             hash, width, count, flag]() {
        const Frame& frame = bamboo::detail::frame();
        std::vector<float> heights(count, 0.0f);
        size_t found = 0;
        for (NodeId i = 0; i < NodeId(frame.node_count()); ++i) {
            const Node& node = frame.node(i);
            if (node.key.size() <= prefix.size()) continue;
            if (node.key.compare(0, prefix.size(), prefix) != 0) continue;
            const char* digits = node.key.c_str() + prefix.size();
            char* end = nullptr;
            const long index = std::strtol(digits, &end, 10);
            if (end == digits || index < 0 || size_t(index) >= count) continue;
            heights[size_t(index)] = node.rect.h;
            ++found;
        }
        bool ok = found == count;
        if (ok) {
            for (float h : heights) ok = ok && h > 0.5f;
        }
        if (ok) {
            Cache fresh;
            fresh.hash = hash;
            fresh.width = width;
            fresh.heights = std::move(heights);
            cache_map()[key] = std::move(fresh);
            ui_ptr->request_repaint();
        }
        // Failed measurements (layout not run yet) retry on the next build.
        ui_ptr->state().set_int(flag, 0);
    });
}

} // namespace bamboo::markdown::ui