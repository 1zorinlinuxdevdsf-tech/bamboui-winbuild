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

#include <string>
#include <vector>

namespace bamboo::markdown::ui {

// Everything a builder needs, resolved once per view: colors and sizes from
// the typography over the theme, plus a block counter for stable state keys.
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

    std::string key{"md"};
    size_t index = 0;
    // Editing: the source parsed this frame. The open block's offsets live
    // in Ui state so they survive rebuilds; the host owns the actual string.
    std::string_view source{};
    // The last block that carries inline text; the streaming caret goes there
    // and nowhere else.
    const Block* caret_at = nullptr;

    [[nodiscard]] std::string state_key(std::string_view suffix, size_t at) const {
        return key + "#" + std::string(suffix) + ":" + std::to_string(at);
    }
    [[nodiscard]] std::string anchor_key(std::string_view id) const {
        return key + "#" + std::string(id);
    }
    [[nodiscard]] int fold(size_t at, int default_fold) const {
        return ui.state().get_int(state_key("fold", at), default_fold);
    }
    [[nodiscard]] bool task_state(size_t at, bool default_done) const {
        return ui.state().get_int(state_key("task", at), default_done ? 1 : 0) != 0;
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
    std::string family{};
    Color color = colors::transparent;
    bool has_color = false;
};

// Flattens an inline tree into TextRuns while building the node's plain text.
// Selection offsets are byte offsets into that text, so run texts must add up
// to exactly `plain`.
void collect_runs(const Ctx& ctx, const std::vector<Inline>& inlines, const Inherit& style,
                  std::vector<TextRun>& runs, std::string& plain);

Element block(Ctx& ctx, const Block& b);
Element code_block(Ctx& ctx, const Block& b);
Element table(Ctx& ctx, const Block& b);
Element list_block(Ctx& ctx, const Block& b);
Element callout_box(Ctx& ctx, const Block& b);
Element details_box(Ctx& ctx, const Block& b);
Element properties_box(Ctx& ctx);
Element footnotes_section(Ctx& ctx);
Element paragraph_text(Ctx& ctx, const std::vector<Inline>& inlines, float size, FontWeight weight,
                       Color color, bool selectable = true, bool caret = false,
                       float weight_num = 0.0f);
Element image_block(Ctx& ctx, const Inline& n);
Element embed_block(Ctx& ctx, const Inline& n);
Element block_editor(Ctx& ctx, const Block& b);
std::string default_callout_title(const std::string& type);

// Whole document (used by api.cpp) and the outline.
Element document(Ui& ui, const ViewProps& props);
Element outline(Ui& ui, const Document& doc, std::string_view key, int max_level);

// Virtualization helpers (virtual.cpp): a per-view height cache filled by a
// post-layout measurement timer.
uint64_t virtual_hash(std::string_view value);
uint64_t virtual_style_hash(const Ctx& ctx);
bool virtual_heights(const std::string& key, uint64_t hash, float width, size_t blocks,
                     std::vector<float>& out);
void schedule_virtual_measure(Ui& ui, std::string key, std::string prefix, std::string scroll_key,
                              uint64_t hash, float width, size_t count);

// Type color for a callout name ("note", "warning", …).
Color callout_color(const std::string& type, const Theme& theme);
std::string_view callout_title(const std::string& type);
std::string_view callout_icon(const std::string& type);

} // namespace bamboo::markdown::ui