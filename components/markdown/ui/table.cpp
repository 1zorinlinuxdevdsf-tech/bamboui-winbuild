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

// GFM tables on the grid primitive: every column is an equal fraction, header
// cells carry the surface tint, and the outer box is clipped to the radius.

#include "MarkdownUi.hpp"

#include <bamboo/ui/cursor.hpp>

#include <algorithm>

namespace bamboo::markdown::ui {

namespace {

Element cell_text(Ctx& ctx, const TableCell& cell, bool header, Align align) {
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
    if (align == Align::Center) el.text_align(TextAlign::Center);
    else if (align == Align::Right) el.text_align(TextAlign::End);
    return el;
}

} // namespace

Element table(Ctx& ctx, const Block& b) {
    const int columns = std::max(1, int(b.aligns.empty() ? (b.rows.empty() ? 1 : b.rows[0].size())
                                                         : b.aligns.size()));
    Element box = col().w(pct(100.0f)).rounded(ctx.theme.radius_sm)
                      .border(1.0f, ctx.border).clip();
    Element grid_el = div().w(pct(100.0f)).grid().grid_cols(equal_tracks(columns));

    for (size_t r = 0; r < b.rows.size(); ++r) {
        const bool header = r == 0 && !b.rows.empty();
        // The header row is followed by a hairline even when a body row is
        // missing, which is how a header-only table still reads as a table.
        for (int c = 0; c < columns; ++c) {
            const TableCell empty;
            const TableCell& cell = r < b.rows.size() && size_t(c) < b.rows[r].size()
                                        ? b.rows[r][size_t(c)]
                                        : empty;
            const Align align = size_t(c) < b.aligns.size() ? b.aligns[size_t(c)] : Align::None;
            Element cell_el = div().p(ctx.size * 0.5f).w(pct(100.0f))
                                  .border(0.5f, with_alpha(ctx.border, 0.7f))
                                  .bg(header ? with_alpha(ctx.code_bg, 0.7f) : colors::transparent);
            cell_el.child(cell_text(ctx, cell, header, align));
            if (header && ctx.props.parts.table_header_cell) {
                ctx.props.parts.table_header_cell(cell_el);
            } else if (!header && ctx.props.parts.table_cell) {
                ctx.props.parts.table_cell(cell_el);
            }
            grid_el.child(std::move(cell_el));
        }
    }
    box.child(std::move(grid_el));
    if (ctx.props.parts.table) ctx.props.parts.table(box);
    return box;
}

} // namespace bamboo::markdown::ui