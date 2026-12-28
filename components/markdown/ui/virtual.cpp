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

// Block virtualization: bounded thread-safe LRU height cache keyed by the
// Ui instance + view key + complete style hash + width, measured after
// layout and updated incrementally for mounted windows. The anchor registry
// lets outline() and internal links jump to unmounted headings.

#include "MarkdownUi.hpp"

#include <bamboo/components/text/TextApi.hpp>

#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <list>
#include <map>
#include <mutex>
#include <string>
#include <unordered_map>

namespace bamboo::markdown::ui {

namespace {

struct HeightEntry {
    uint64_t instance = 0;
    std::string key;
    uint64_t hash = 0;
    float width = 0.0f;
    size_t blocks = 0;
    std::vector<float> heights;
};

struct HeightCache {
    std::mutex mutex;
    std::list<HeightEntry> lru;
    std::unordered_map<std::string, std::list<HeightEntry>::iterator> index;
    static constexpr size_t kMax = 32;
};

HeightCache& height_cache() {
    static HeightCache cache;
    return cache;
}

std::string height_map_key(uint64_t instance, std::string_view key) {
    return std::to_string(instance) + "\x1f" + std::string(key);
}

struct AnchorEntry {
    std::string key;
    std::map<std::string, float, std::less<>> anchors;
};

struct AnchorCache {
    std::mutex mutex;
    std::list<AnchorEntry> lru;
    std::unordered_map<std::string, std::list<AnchorEntry>::iterator> index;
    static constexpr size_t kMax = 32;
};

AnchorCache& anchor_cache() {
    static AnchorCache cache;
    return cache;
}

uint32_t float_bits(float value) {
    uint32_t bits = 0;
    std::memcpy(&bits, &value, sizeof(bits));
    return bits;
}

bool all_positive(const std::vector<float>& heights) {
    for (float h : heights) {
        if (h <= 0.5f) return false;
    }
    return true;
}

struct MeasureMeasure {
    std::string key;
    std::string prefix;
    std::string scroll_key;
    uint64_t hash = 0;
    float width = 0.0f;
    size_t count = 0;
    uint64_t instance = 0;
    std::string flag;
};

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
    uint64_t h = 0xCBF29CE484222325ull;
    auto mix_byte = [&](uint8_t b) {
        h ^= b;
        h *= 0x100000001B3ull;
    };
    auto mix_num = [&](uint64_t v) {
        for (int i = 0; i < 8; ++i) mix_byte(uint8_t((v >> (i * 8)) & 0xFF));
    };
    auto mix_float = [&](float v) { mix_num(float_bits(v)); };
    auto mix_bool = [&](bool v) { mix_byte(v ? 1 : 0); };
    auto mix_str = [&](std::string_view s) {
        mix_num(s.size());
        for (char c : s) mix_byte(uint8_t(c));
        mix_byte(0xFF);
    };
    auto mix_color = [&](Color c) {
        mix_byte(c.r); mix_byte(c.g); mix_byte(c.b); mix_byte(c.a);
    };
    const Typography& type = ctx.props.typography;
    mix_float(ctx.size);
    mix_float(ctx.line_height);
    mix_float(ctx.code_size);
    mix_float(ctx.code_line);
    mix_float(ctx.gap);
    mix_float(type.size);
    mix_float(type.line_height);
    mix_float(type.block_gap);
    for (float scale : type.heading_scale) mix_float(scale);
    mix_num(uint64_t(type.heading_weight));
    mix_float(type.heading_weight_num);
    mix_str(type.font_family);
    mix_str(type.code_family);
    mix_float(type.code_scale);
    mix_float(type.max_width);
    mix_float(txt::api::text_scale());
    mix_color(ctx.text); mix_color(ctx.muted); mix_color(ctx.heading); mix_color(ctx.link);
    mix_color(ctx.border); mix_color(ctx.code_bg); mix_color(ctx.mark_bg); mix_color(ctx.tag_bg);
    mix_color(ctx.quote_bar); mix_color(ctx.surface); mix_color(ctx.search_bg);
    mix_color(ctx.table_header_bg);
    const ViewProps& p = ctx.props;
    mix_bool(p.selectable); mix_bool(p.streaming); mix_bool(p.scroll);
    mix_bool(p.copy_button); mix_bool(p.line_numbers); mix_bool(p.highlight);
    mix_bool(p.show_properties); mix_bool(p.footnotes_section); mix_bool(p.callout_icons);
    mix_bool(p.code_wrap); mix_bool(p.math_typeset); mix_bool(p.heading_permalinks);
    mix_bool(p.show_footnote_backrefs); mix_bool(p.show_outline_active);
    mix_bool(p.properties_editable); mix_bool(p.search_highlight);
    mix_str(p.search_query);
    mix_bool(p.search_case_sensitive);
    mix_num(p.style_version);
    mix_float(p.code_max_height);
    mix_num(uint64_t(p.embed_depth));
    mix_bool(p.options.gfm); mix_bool(p.options.obsidian); mix_bool(p.options.math);
    mix_bool(p.options.frontmatter); mix_bool(p.options.emoji); mix_bool(p.options.html);
    mix_bool(p.options.containers); mix_bool(p.options.definitions); mix_bool(p.options.block_ids);
    mix_bool(p.options.heading_attributes); mix_bool(p.options.inline_footnotes);
    mix_bool(p.options.super_script); mix_bool(p.options.smart_punctuation);
    mix_bool(p.options.email_autolinks); mix_bool(p.options.toc);
    mix_num(uint64_t(uint32_t(p.options.max_depth)));
    mix_num(uint64_t(p.options.max_columns));
    // Presence of hooks/parts that can change heights (function values can't be
    // compared; presence plus target_type name catches swaps between kinds).
    auto mix_fn = [&](const auto& fn) {
        mix_bool(static_cast<bool>(fn));
        if (fn) {
            const char* name = fn.target_type().name();
            if (name) mix_str(name);
        }
    };
    mix_fn(p.parts.document); mix_fn(p.parts.paragraph);
    for (const auto& fn : p.parts.heading) mix_fn(fn);
    mix_fn(p.parts.heading_permalink); mix_fn(p.parts.quote); mix_fn(p.parts.callout);
    mix_fn(p.parts.callout_head); mix_fn(p.parts.callout_icon); mix_fn(p.parts.callout_title);
    mix_bool(!p.parts.callout_type.empty());
    mix_fn(p.parts.container); mix_fn(p.parts.definition); mix_fn(p.parts.details);
    mix_fn(p.parts.code_block); mix_fn(p.parts.code_header); mix_fn(p.parts.code_body);
    mix_fn(p.parts.math_block); mix_fn(p.parts.list); mix_fn(p.parts.list_item);
    mix_fn(p.parts.list_marker); mix_fn(p.parts.table); mix_fn(p.parts.table_row);
    mix_fn(p.parts.table_header); mix_fn(p.parts.table_caption);
    mix_fn(p.parts.table_header_cell); mix_fn(p.parts.table_cell); mix_fn(p.parts.rule);
    mix_fn(p.parts.image); mix_fn(p.parts.image_caption); mix_fn(p.parts.footnote_ref);
    mix_fn(p.parts.footnote_item); mix_fn(p.parts.footnotes); mix_fn(p.parts.properties);
    mix_fn(p.parts.property_key); mix_fn(p.parts.property_value); mix_fn(p.parts.toc);
    mix_fn(p.labels.translate);
    for (const auto& [type, part] : p.parts.callout_type) {
        mix_str(type);
        mix_fn(part);
    }
    mix_fn(p.resolve_callout_icon); mix_fn(p.resolve_image); mix_fn(p.resolve_embed);
    mix_bool(!p.render_code.empty()); mix_fn(p.highlighter); mix_fn(p.render_math);
    mix_bool(p.syntax_provider != nullptr); mix_bool(!p.extensions.empty());
    mix_fn(p.image_loader); mix_fn(p.on_property_change);
    // Labels affect text widths.
    mix_str(p.labels.copy); mix_str(p.labels.copied); mix_str(p.labels.copy_table);
    mix_str(p.labels.copy_math); mix_str(p.labels.properties); mix_str(p.labels.footnotes);
    mix_str(p.labels.details); mix_str(p.labels.code); mix_str(p.labels.outline);
    mix_str(p.labels.toc); mix_str(p.labels.image_unavailable); mix_str(p.labels.image_loading);
    mix_str(p.labels.image_blocked); mix_str(p.labels.footnote_back);
    return h;
}

bool virtual_heights(const Ctx& ctx, uint64_t hash, float width, size_t blocks,
                     std::vector<float>& out) {
    const uint64_t instance = reinterpret_cast<uintptr_t>(&ctx.ui);
    HeightCache& cache = height_cache();
    std::lock_guard<std::mutex> lock(cache.mutex);
    const std::string map_key = height_map_key(instance, ctx.key);
    const auto it = cache.index.find(map_key);
    if (it == cache.index.end()) return false;
    HeightEntry& entry = *it->second;
    if (entry.hash != hash || entry.width != width || entry.blocks != blocks ||
        entry.heights.size() != blocks) {
        return false;
    }
    if (!all_positive(entry.heights)) return false;
    cache.lru.splice(cache.lru.begin(), cache.lru, it->second);
    out = entry.heights;
    return true;
}

void virtual_store_heights(const Ctx& ctx, uint64_t hash, float width, size_t blocks,
                           std::vector<float> heights) {
    if (heights.size() != blocks) return;
    const uint64_t instance = reinterpret_cast<uintptr_t>(&ctx.ui);
    HeightCache& cache = height_cache();
    std::lock_guard<std::mutex> lock(cache.mutex);
    const std::string map_key = height_map_key(instance, ctx.key);
    const auto it = cache.index.find(map_key);
    if (it != cache.index.end()) {
        HeightEntry& entry = *it->second;
        if (entry.hash == hash && entry.width == width && entry.blocks == blocks &&
            entry.heights.size() == blocks) {
            for (size_t i = 0; i < blocks; ++i) {
                if (heights[i] > 0.5f) entry.heights[i] = heights[i];
            }
            cache.lru.splice(cache.lru.begin(), cache.lru, it->second);
            return;
        }
        cache.lru.erase(it->second);
        cache.index.erase(it);
    }
    if (!all_positive(heights)) return;
    HeightEntry entry;
    entry.instance = instance;
    entry.key = ctx.key;
    entry.hash = hash;
    entry.width = width;
    entry.blocks = blocks;
    entry.heights = std::move(heights);
    cache.lru.push_front(std::move(entry));
    cache.index[map_key] = cache.lru.begin();
    while (cache.lru.size() > HeightCache::kMax) {
        const HeightEntry& last = cache.lru.back();
        cache.index.erase(height_map_key(last.instance, last.key));
        cache.lru.pop_back();
    }
}

void schedule_virtual_measure(Ui& ui, std::string key, std::string prefix, std::string scroll_key,
                              uint64_t hash, float width, size_t count) {
    const std::string flag = key + "#measuring";
    if (ui.state().get_int(flag, 0) != 0) return;
    ui.state().set_int(flag, 1);
    Ui* ui_ptr = &ui;
    ui.schedule_after(0.0f, [ui_ptr, key = std::move(key), prefix = std::move(prefix),
                             scroll_key = std::move(scroll_key), hash, width, count, flag]() {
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
            if (node.rect.h > 0.5f) {
                heights[size_t(index)] = node.rect.h;
                ++found;
            }
        }
        // Merge into the cache: an existing entry is updated incrementally
        // for the mounted window; a fresh entry is stored only when all
        // heights were measured.
        HeightCache& cache = height_cache();
        {
            const uint64_t instance = reinterpret_cast<uintptr_t>(ui_ptr);
            std::lock_guard<std::mutex> lock(cache.mutex);
            const std::string map_key = height_map_key(instance, key);
            const auto it = cache.index.find(map_key);
            if (it != cache.index.end()) {
                HeightEntry& entry = *it->second;
                if (entry.hash == hash && entry.width == width && entry.blocks == count &&
                    entry.heights.size() == count) {
                    bool changed = false;
                    for (size_t i = 0; i < count; ++i) {
                        if (heights[i] > 0.5f && entry.heights[i] != heights[i]) {
                            entry.heights[i] = heights[i];
                            changed = true;
                        }
                    }
                    if (changed) ui_ptr->request_repaint();
                    ui_ptr->state().set_int(flag, 0);
                    (void)scroll_key;
                    return;
                }
                cache.lru.erase(it->second);
                cache.index.erase(it);
            }
            if (found == count && all_positive(heights)) {
                HeightEntry entry;
                entry.instance = instance;
                entry.key = key;
                entry.hash = hash;
                entry.width = width;
                entry.blocks = count;
                entry.heights = std::move(heights);
                cache.lru.push_front(std::move(entry));
                cache.index[map_key] = cache.lru.begin();
                while (cache.lru.size() > HeightCache::kMax) {
                    const HeightEntry& last = cache.lru.back();
                    cache.index.erase(height_map_key(last.instance, last.key));
                    cache.lru.pop_back();
                }
                ui_ptr->request_repaint();
            }
        }
        // Failed measurements (layout not run yet) retry on the next build.
        ui_ptr->state().set_int(flag, 0);
        (void)scroll_key;
    });
}

void virtual_register_anchors(const std::string& key,
                              std::map<std::string, float, std::less<>> anchors) {
    AnchorCache& cache = anchor_cache();
    std::lock_guard<std::mutex> lock(cache.mutex);
    const auto it = cache.index.find(key);
    if (it != cache.index.end()) {
        it->second->anchors = std::move(anchors);
        cache.lru.splice(cache.lru.begin(), cache.lru, it->second);
        return;
    }
    cache.lru.push_front(AnchorEntry{key, std::move(anchors)});
    cache.index[key] = cache.lru.begin();
    while (cache.lru.size() > AnchorCache::kMax) {
        cache.index.erase(cache.lru.back().key);
        cache.lru.pop_back();
    }
}

bool virtual_lookup_anchor(const std::string& key, std::string_view id, float& offset) {
    AnchorCache& cache = anchor_cache();
    std::lock_guard<std::mutex> lock(cache.mutex);
    const auto it = cache.index.find(key);
    if (it == cache.index.end()) return false;
    const auto found = it->second->anchors.find(id);
    if (found == it->second->anchors.end()) return false;
    offset = found->second;
    return true;
}

bool virtual_anchor_list(const std::string& key, std::string_view id, float scroll,
                         float& active_offset, std::string& active_id) {
    AnchorCache& cache = anchor_cache();
    std::lock_guard<std::mutex> lock(cache.mutex);
    const auto it = cache.index.find(key);
    if (it == cache.index.end() || it->second->anchors.empty()) return false;
    if (!id.empty()) {
        const auto found = it->second->anchors.find(id);
        if (found == it->second->anchors.end()) return false;
        active_offset = found->second;
        active_id = std::string(id);
        return true;
    }
    float best = 0.0f;
    std::string best_id;
    bool any = false;
    for (const auto& [anchor, offset] : it->second->anchors) {
        if (offset <= scroll + 12.0f) {
            if (!any || offset >= best) {
                best = offset;
                best_id = anchor;
                any = true;
            }
        }
    }
    if (!any) {
        // Above the first heading: pick the first in document order by offset.
        float first = 0.0f;
        bool first_any = false;
        for (const auto& [anchor, offset] : it->second->anchors) {
            if (!first_any || offset < first) {
                first = offset;
                best_id = anchor;
                first_any = true;
            }
        }
        if (!first_any) return false;
        best = first;
    }
    active_offset = best;
    active_id = best_id;
    return true;
}

} // namespace bamboo::markdown::ui

namespace bamboo::markdown {

void clear_virtual_cache() {
    {
        ui::HeightCache& cache = ui::height_cache();
        std::lock_guard<std::mutex> lock(cache.mutex);
        cache.index.clear();
        cache.lru.clear();
    }
    {
        ui::AnchorCache& cache = ui::anchor_cache();
        std::lock_guard<std::mutex> lock(cache.mutex);
        cache.index.clear();
        cache.lru.clear();
    }
}

} // namespace bamboo::markdown
