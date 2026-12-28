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
#include <bamboo/components/markdown/MarkdownApi.hpp>
#include <bamboo/components/markdown/MarkdownDocument.hpp>
#include <bamboo/components/markdown/MarkdownTypes.hpp>
#include <bamboo/core/app.hpp>
#include <bamboo/ui/theme.hpp>

#include <map>
#include <string>
#include <vector>

namespace bamboo::markdown::ui {

// Everything a builder needs, resolved once per view: colors and sizes from
// the typography over the theme, plus labels, search state and stable block
// state helpers. State keys use Block::stable_id, never byte offsets, so
// folds, task overrides, copy feedback and raw edit sessions stay attached to
// the right block when edits shift lines around.
struct Ctx {
    Ui& ui;
    const ViewProps& props;
    const Theme& theme;

    float size = 15.0f;
    float line_height = 1.6f;
    float gap = 0.0f;
    float code_size = 13.5f;
    float code_line = 1.55f;
    std::string family{};
    std::string code_family{"monospace"};

    Color text{};
    Color muted{};
    Color heading{};
    Color link{};
    Color border{};
    Color code_bg{};
    Color mark_bg{};
    Color tag_bg{};
    Color quote_bar{};
    Color surface{};
    Color search_bg{};
    Color table_header_bg{};

    std::string key{"md"};
    size_t index = 0;
    std::string_view source{};
    const Document* document = nullptr;
    Labels labels{};
    std::string search_query_lower{};
    bool search_enabled = false;

    // Editing: the source parsed this frame. The open block's offsets live
    // in Ui state so they survive rebuilds; the host owns the actual string.
    const Block* caret_at = nullptr;
    const Block* caret_block = nullptr; // non-text final block for streaming overlay
    std::map<std::string, std::string, std::less<>> link_titles{};

    [[nodiscard]] std::string state_key(std::string_view suffix, uint64_t id) const {
        return key + "#" + std::string(suffix) + ":" + std::to_string(id);
    }
    [[nodiscard]] std::string block_state(std::string_view suffix, const Block& b) const {
        return state_key(suffix, b.stable_id);
    }
    [[nodiscard]] std::string block_key(const Block& b) const {
        return key + "#blk:" + std::to_string(b.stable_id);
    }
    [[nodiscard]] std::string anchor_key(std::string_view id) const {
        return key + "#" + std::string(id);
    }
    [[nodiscard]] int fold(const Block& b, int default_fold) const {
        return ui.state().get_int(block_state("fold", b), default_fold);
    }
    [[nodiscard]] bool task_state(const Block& b, bool default_done) const {
        return ui.state().get_int(block_state("task", b), default_done ? 1 : 0) != 0;
    }
};

// One inline style inherited down the tree while runs are collected.
struct Inherit {
    FontWeight weight = FontWeight::Regular;
    float weight_num = 0.0f;
    bool italic = false;
    bool underline = false;
    bool strikethrough = false;
    bool code = false;
    bool mark = false; // ==highlight== / <mark>
    std::string family{};
    Color color = colors::transparent;
    bool has_color = false;
};

// Label lookup: applies Labels::translate (i18n callback) over the built-in
// field values. No UI string is hardcoded outside the Labels table.
std::string label(const Ctx& ctx, std::string_view key);
std::string label_with_fallback(const Ctx& ctx, std::string_view key,
                                std::string_view fallback);

// Flattens an inline tree into TextRuns while building the node's plain text.
// Selection offsets are byte offsets into that text, so run texts must add up
// to exactly `plain`. Recursively traverses every inline kind, including
// links/images/code nested inside ==highlight==.
void collect_runs(const Ctx& ctx, const std::vector<Inline>& inlines, const Inherit& style,
                  std::vector<TextRun>& runs, std::string& plain);

Element block(Ctx& ctx, const Block& b, int depth = 0);
Element code_block(Ctx& ctx, const Block& b);
Element table(Ctx& ctx, const Block& b);
Element list_block(Ctx& ctx, const Block& b, int depth = 0);
Element callout_box(Ctx& ctx, const Block& b, int depth = 0);
Element details_box(Ctx& ctx, const Block& b, int depth = 0);
Element container_box(Ctx& ctx, const Block& b, int depth = 0);
Element definition_block(Ctx& ctx, const Block& b, int depth = 0);
Element properties_box(Ctx& ctx, const Document& doc);
Element footnotes_section(Ctx& ctx, const Document& doc);
Element paragraph_text(Ctx& ctx, const std::vector<Inline>& inlines, float size, FontWeight weight,
                       Color color, bool selectable = true, bool caret = false,
                       float weight_num = 0.0f);
Element image_block(Ctx& ctx, const Inline& n);
Element embed_block(Ctx& ctx, const Inline& n);
Element math_block(Ctx& ctx, const Block& b);
Element block_editor(Ctx& ctx, const Block& b);
Element outline_view(Ctx& ctx, const Document& doc, const OutlineProps& props);
std::string default_callout_title(const std::string& type);
bool is_image_target(std::string_view target);

// Whole document (used by api.cpp) and the outline.
Element document(Ui& ui, const ViewProps& props);
Element outline(Ui& ui, const Document& doc, std::string_view key, int max_level);
Element outline(Ui& ui, const Document& doc, const OutlineProps& props);

// Virtualization helpers (virtual.cpp): per-view height cache filled by a
// post-layout measurement timer and the measured anchor map used by outline()
// and internal links for unmounted headings.
uint64_t virtual_hash(std::string_view value);
uint64_t virtual_style_hash(const Ctx& ctx);
bool virtual_heights(const Ctx& ctx, uint64_t hash, float width, size_t blocks,
                     std::vector<float>& out);
void virtual_store_heights(const Ctx& ctx, uint64_t hash, float width, size_t blocks,
                           std::vector<float> heights);
void schedule_virtual_measure(Ui& ui, std::string key, std::string prefix, std::string scroll_key,
                              uint64_t hash, float width, size_t count);
void virtual_register_anchors(const std::string& key,
                              std::map<std::string, float, std::less<>> anchors);
bool virtual_lookup_anchor(const std::string& key, std::string_view id, float& offset);
bool virtual_anchor_list(const std::string& key, std::string_view id, float scroll,
                         float& active_offset, std::string& active_id);

// Copy helper for code/table/math buttons (i18n feedback uses stable keys).
Element copy_button(Ctx& ctx, const std::string& code, const std::string& stable_key,
                    std::string_view text_key);

// Callout data tables (public helpers kept for compatibility).
Color callout_color(const std::string& type, const Theme& theme);
std::string_view callout_title(const std::string& type);
std::string callout_icon(const std::string& type);

// ViewProps propagation for embeds: every hook/part/policy is copied.
void inherit_view_props(const ViewProps& from, ViewProps& to);

} // namespace bamboo::markdown::ui
