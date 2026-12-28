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

// GFM tables: content-aware min/max column widths computed from the plain
// text, horizontal scroll for wide tables, optional caption and copy button,
// failure-safe missing cells, per-column alignment and per-row/cell parts.
// Works for any number of columns (flex rows, not limited by the 12-track
// GridTemplate cap).

#include "MarkdownUi.hpp"

#include <bamboo/ui/cursor.hpp>

#include <algorithm>
#include <cmath>

namespace bamboo::markdown::ui {

namespace {

Element cell_text(Ctx& ctx, const TableCell& cell, bool header, Align align, float width) {
    Inherit style;
    style.weight = header ? FontWeight::SemiBold : FontWeight::Regular;
    std::vector<TextRun> runs;
    std::string plain;
    collect_runs(ctx, cell.content, style, runs, plain);
    Element el = text(plain);
    if (!runs.empty()) el.text_runs(std::move(runs));
    el.text_size(ctx.size * 0.94f).font_family(ctx.family)
        .text_color(header ? ctx.heading : ctx.text).leading(ctx.line_height * 0.95f)
        .w(pct(100.0f)).text_selectable(ctx.props.selectable);
    if (!ctx.props.selectable) el.disable_cursor(Cursor::IBeam);
    if (align == Align::Center) el.text_align(TextAlign::Center);
    else if (align == Align::Right) el.text_align(TextAlign::End);
    el.max_w(px(std::max(20.0f, width)));
    return el;
}

float estimate_word_width(std::string_view s) {
    size_t longest = 0, current = 0;
    for (char c : s) {
        if (c == ' ' || c == '\t' || c == '\n') {
            longest = std::max(longest, current);
            current = 0;
        } else if ((static_cast<unsigned char>(c) & 0xC0) != 0x80) {
            ++current;
        }
    }
    return float(std::max(longest, current));
}

float estimate_line_width(std::string_view s) {
    size_t longest = 0, current = 0;
    for (char c : s) {
        if (c == '\n') {
            longest = std::max(longest, current);
            current = 0;
        } else if ((static_cast<unsigned char>(c) & 0xC0) != 0x80) {
            ++current;
        }
    }
    return float(std::max(longest, current));
}

std::string table_markdown(const Block& b) {
    Document doc;
    doc.blocks.push_back(b);
    return to_markdown(doc);
}

} // namespace

Element table(Ctx& ctx, const Block& b) {
    const size_t columns = std::max<size_t>(
        1, !b.aligns.empty() ? b.aligns.size()
                             : (b.rows.empty() ? 1 : b.rows[0].size()));
    const float char_w = ctx.size * 0.56f;
    const float pad = ctx.size * 1.05f;
    std::vector<float> widths(columns, ctx.size * 4.0f);
    std::vector<float> mins(columns, ctx.size * 3.0f);
    for (size_t c = 0; c < columns; ++c) {
        float longest_line = 0.0f;
        float longest_word = 0.0f;
        for (const auto& row : b.rows) {
            if (c >= row.size()) continue;
            const std::string plain = plain_text(row[c].content);
            longest_line = std::max(longest_line, estimate_line_width(plain));
            longest_word = std::max(longest_word, estimate_word_width(plain));
        }
        const float min_chars = std::min(12.0f, std::max(2.0f, longest_word));
        const float desired_chars = std::min(42.0f, std::max(6.0f, longest_line));
        mins[c] = std::max(ctx.size * 3.0f, min_chars * char_w + pad);
        widths[c] = std::max(mins[c], std::min(360.0f, desired_chars * char_w + pad));
    }
    float total = 0.0f;
    for (float w : widths) total += w;
    float avail = ctx.props.typography.max_width > 0.0f ? ctx.props.typography.max_width
                                                         : ctx.ui.width();
    if (avail <= 0.0f) avail = 640.0f;
    if (total < avail && total > 0.0f) {
        const float scale = avail / total;
        for (float& w : widths) w *= scale;
        total = avail;
    }
    total = std::max(total, 1.0f);

    Element box = col().w(pct(100.0f)).gap(0.0f);
    if (!b.caption.empty() || ctx.props.copy_button) {
        Element toolbar = row().w(pct(100.0f)).items_center().justify_between().gap(6.0f)
                              .pb(ctx.size * 0.25f);
        if (!b.caption.empty()) {
            Element cap = text(b.caption);
            cap.text_size(ctx.size * 0.82f).font_family(ctx.family).text_color(ctx.muted)
                .text_wrap(TextWrap::Wrap).text_selectable(ctx.props.selectable);
            if (!ctx.props.selectable) cap.disable_cursor(Cursor::IBeam);
            if (ctx.props.parts.table_caption) ctx.props.parts.table_caption(cap);
            toolbar.child(std::move(cap));
        } else {
            toolbar.child(div());
        }
        if (ctx.props.copy_button) {
            toolbar.child(copy_button(ctx, table_markdown(b),
                                      ctx.block_state("copied_table", b), "copy_table"));
        }
        box.child(std::move(toolbar));
    }

    Element scroller = col().w(pct(100.0f)).scroll_enabled(true)
                           .scroll_key(ctx.block_state("table_scroll", b))
                           .rounded(ctx.theme.radius_sm).border(1.0f, ctx.border).clip();
    ScrollOptions so;
    so.enabled = true;
    so.mode = ScrollbarMode::Auto;
    so.mode_x = ScrollbarMode::Auto;
    so.axis = ScrollAxis::Horizontal;
    so.reserve_space = false;
    scroller.scroll_options(so);

    Element grid_el = col().w(px(total)).shrink(0.0f);
    for (size_t r = 0; r < b.rows.size(); ++r) {
        const bool header = r == 0;
        Element row_el = row().w(px(total)).items_stretch().shrink(0.0f);
        for (size_t c = 0; c < columns; ++c) {
            const TableCell empty;
            const TableCell& cell = c < b.rows[r].size() ? b.rows[r][c] : empty;
            const Align align = c < b.aligns.size() ? b.aligns[c] : Align::None;
            Element cell_el = div().p(ctx.size * 0.45f).w(px(widths[c])).shrink(0.0f)
                                  .border(0.5f, with_alpha(ctx.border, 0.7f))
                                  .bg(header ? with_alpha(ctx.table_header_bg, 0.7f)
                                             : colors::transparent);
            cell_el.child(cell_text(ctx, cell, header, align, widths[c] - ctx.size * 0.9f));
            if (header && ctx.props.parts.table_header_cell) {
                ctx.props.parts.table_header_cell(cell_el);
            } else if (!header && ctx.props.parts.table_cell) {
                ctx.props.parts.table_cell(cell_el);
            }
            row_el.child(std::move(cell_el));
        }
        if (header && ctx.props.parts.table_header) ctx.props.parts.table_header(row_el);
        if (ctx.props.parts.table_row) ctx.props.parts.table_row(row_el);
        grid_el.child(std::move(row_el));
    }
    scroller.child(std::move(grid_el));
    box.child(std::move(scroller));
    box.key(ctx.block_key(b));
    if (ctx.props.parts.table) ctx.props.parts.table(box);
    return box;
}

} // namespace bamboo::markdown::ui
