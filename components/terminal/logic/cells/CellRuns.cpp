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

#include "CellRuns.hpp"

#include <algorithm>

namespace bamboo::terminal::cells {

namespace {

void append_utf8(std::string& out, uint32_t cp) {
    if (cp == 0) cp = ' ';
    if (cp < 0x80) {
        out.push_back(char(cp));
    } else if (cp < 0x800) {
        out.push_back(char(0xC0 | (cp >> 6)));
        out.push_back(char(0x80 | (cp & 0x3F)));
    } else if (cp < 0x10000) {
        out.push_back(char(0xE0 | (cp >> 12)));
        out.push_back(char(0x80 | ((cp >> 6) & 0x3F)));
        out.push_back(char(0x80 | (cp & 0x3F)));
    } else {
        out.push_back(char(0xF0 | (cp >> 18)));
        out.push_back(char(0x80 | ((cp >> 12) & 0x3F)));
        out.push_back(char(0x80 | ((cp >> 6) & 0x3F)));
        out.push_back(char(0x80 | (cp & 0x3F)));
    }
}

bool same_color(Color a, Color b) {
    return a.r == b.r && a.g == b.g && a.b == b.b && a.a == b.a;
}

} // namespace

int box_plan(uint32_t cp) {
    // Arms: 0x01 up, 0x02 down, 0x04 left, 0x08 right.
    // Extra: 0x10 heavy, 0x20 double, 0x40 diagonal '/', 0x80 diagonal '\'.
    // This is the convention DrawBoxGeometry uses. The old Innerta BoxPlan
    // table had corners/T-junctions with left/right swapped, which is what
    // left a hole at ┌/┐/├/┤ and made the box look open.
    switch (cp) {
        case 0x2500: case 0x2504: case 0x2508: case 0x254C: return 0x0C;
        case 0x2501: case 0x2505: case 0x2509: case 0x254D: return 0x1C;
        case 0x2502: case 0x2506: case 0x250A: case 0x254E: return 0x03;
        case 0x2503: case 0x2507: case 0x250B: case 0x254F: return 0x13;
        case 0x250C: return 0x0A; // ┌ down+right
        case 0x250D: case 0x250E: case 0x250F: return 0x1A;
        case 0x2510: return 0x06; // ┐ down+left
        case 0x2511: case 0x2512: case 0x2513: return 0x16;
        case 0x2514: return 0x09; // └ up+right
        case 0x2515: case 0x2516: case 0x2517: return 0x19;
        case 0x2518: return 0x05; // ┘ up+left
        case 0x2519: case 0x251A: case 0x251B: return 0x15;
        case 0x251C: return 0x0B; // ├ up+down+right
        case 0x251D: case 0x251E: case 0x251F: case 0x2520:
        case 0x2521: case 0x2522: case 0x2523: return 0x1B;
        case 0x2524: return 0x07; // ┤ up+down+left
        case 0x2525: case 0x2526: case 0x2527: case 0x2528:
        case 0x2529: case 0x252A: case 0x252B: return 0x17;
        case 0x252C: return 0x0E; // ┬ down+left+right
        case 0x252D: case 0x252E: case 0x252F: case 0x2530:
        case 0x2531: case 0x2532: case 0x2533: return 0x1E;
        case 0x2534: return 0x0D; // ┴ up+left+right
        case 0x2535: case 0x2536: case 0x2537: case 0x2538:
        case 0x2539: case 0x253A: case 0x253B: return 0x1D;
        case 0x253C: return 0x0F; // ┼
        case 0x253D: case 0x253E: case 0x253F: case 0x2540:
        case 0x2541: case 0x2542: case 0x2543: case 0x2544: case 0x2545:
        case 0x2546: case 0x2547: case 0x2548: case 0x2549: case 0x254A:
        case 0x254B: return 0x1F;
        case 0x2550: return 0x2C; // ═
        case 0x2551: return 0x23; // ║
        case 0x2552: case 0x2553: case 0x2554: return 0x2A; // ╒ ╓ ╔ down+right
        case 0x2555: case 0x2556: case 0x2557: return 0x26; // ╕ ╖ ╗ down+left
        case 0x2558: case 0x2559: case 0x255A: return 0x29; // ╘ ╙ ╚ up+right
        case 0x255B: case 0x255C: case 0x255D: return 0x25; // ╛ ╜ ╝ up+left
        case 0x255E: case 0x255F: case 0x2560: return 0x2B; // ╞ ╟ ╠ up+down+right
        case 0x2561: case 0x2562: case 0x2563: return 0x27; // ╡ ╢ ╣ up+down+left
        case 0x2564: case 0x2565: case 0x2566: return 0x2E; // ╤ ╥ ╦ down+left+right
        case 0x2567: case 0x2568: case 0x2569: return 0x2D; // ╧ ╨ ╩ up+left+right
        case 0x256A: case 0x256B: case 0x256C: return 0x2F; // ╪ ╫ ╬
        case 0x256D: return 0x0A; // ╭ down+right
        case 0x256E: return 0x06; // ╮ down+left
        case 0x256F: return 0x05; // ╯ up+left
        case 0x2570: return 0x09; // ╰ up+right
        case 0x2571: return 0x40; // ╱ upper-right to lower-left
        case 0x2572: return 0x80; // ╲ upper-left to lower-right
        case 0x2573: return 0xC0; // ╳
        case 0x2574: return 0x04;
        case 0x2575: return 0x01;
        case 0x2576: return 0x08;
        case 0x2577: return 0x02;
        case 0x2578: return 0x14;
        case 0x2579: return 0x11;
        case 0x257A: return 0x18;
        case 0x257B: return 0x12;
        case 0x257C: return 0x1C;
        case 0x257D: return 0x13;
        case 0x257E: return 0x1C;
        case 0x257F: return 0x13;
        default: return 0;
    }
}

bool is_local_block(uint32_t codepoint) {
    // Full/partial blocks and quadrants. The shade characters are left to the
    // font: their dither pattern is a glyph, not a solid cell fraction.
    return codepoint >= 0x2580 && codepoint <= 0x259F && codepoint != 0x2591 &&
           codepoint != 0x2592 && codepoint != 0x2593;
}

int block_rects(uint32_t codepoint, float rects[4][4]) {
    auto set = [&](int i, float x0, float y0, float x1, float y1) {
        rects[i][0] = x0;
        rects[i][1] = y0;
        rects[i][2] = x1;
        rects[i][3] = y1;
    };
    switch (codepoint) {
        case 0x2580: set(0, 0, 0, 1, 0.5f); return 1;       // ▀
        case 0x2581: set(0, 0, 0.875f, 1, 1); return 1;     // ▁
        case 0x2582: set(0, 0, 0.75f, 1, 1); return 1;      // ▂
        case 0x2583: set(0, 0, 0.625f, 1, 1); return 1;     // ▃
        case 0x2584: set(0, 0, 0.5f, 1, 1); return 1;       // ▄
        case 0x2585: set(0, 0, 0.375f, 1, 1); return 1;     // ▅
        case 0x2586: set(0, 0, 0.25f, 1, 1); return 1;      // ▆
        case 0x2587: set(0, 0, 0.125f, 1, 1); return 1;     // ▇
        case 0x2588: set(0, 0, 0, 1, 1); return 1;          // █
        case 0x2589: set(0, 0, 0, 0.875f, 1); return 1;     // ▉
        case 0x258A: set(0, 0, 0, 0.75f, 1); return 1;      // ▊
        case 0x258B: set(0, 0, 0, 0.625f, 1); return 1;     // ▋
        case 0x258C: set(0, 0, 0, 0.5f, 1); return 1;       // ▌
        case 0x258D: set(0, 0, 0, 0.375f, 1); return 1;     // ▍
        case 0x258E: set(0, 0, 0, 0.25f, 1); return 1;      // ▎
        case 0x258F: set(0, 0, 0, 0.125f, 1); return 1;     // ▏
        case 0x2590: set(0, 0.5f, 0, 1, 1); return 1;       // ▐
        case 0x2594: set(0, 0, 0, 1, 0.125f); return 1;     // ▔
        case 0x2595: set(0, 0.875f, 0, 1, 1); return 1;     // ▕
        case 0x2596: set(0, 0, 0.5f, 0.5f, 1); return 1;    // ▖
        case 0x2597: set(0, 0.5f, 0.5f, 1, 1); return 1;    // ▗
        case 0x2598: set(0, 0, 0, 0.5f, 0.5f); return 1;    // ▘
        case 0x2599:
            set(0, 0, 0, 0.5f, 0.5f);
            set(1, 0, 0.5f, 0.5f, 1);
            set(2, 0.5f, 0.5f, 1, 1);
            return 3;                                        // ▙
        case 0x259A:
            set(0, 0, 0, 0.5f, 0.5f);
            set(1, 0.5f, 0.5f, 1, 1);
            return 2;                                        // ▚
        case 0x259B:
            set(0, 0, 0, 0.5f, 0.5f);
            set(1, 0.5f, 0, 1, 0.5f);
            set(2, 0, 0.5f, 0.5f, 1);
            return 3;                                        // ▛
        case 0x259C:
            set(0, 0, 0, 0.5f, 0.5f);
            set(1, 0.5f, 0, 1, 0.5f);
            set(2, 0.5f, 0.5f, 1, 1);
            return 3;                                        // ▜
        case 0x259D: set(0, 0.5f, 0, 1, 0.5f); return 1;    // ▝
        case 0x259E:
            set(0, 0.5f, 0, 1, 0.5f);
            set(1, 0, 0.5f, 0.5f, 1);
            return 2;                                        // ▞
        case 0x259F:
            set(0, 0.5f, 0, 1, 0.5f);
            set(1, 0, 0.5f, 0.5f, 1);
            set(2, 0.5f, 0.5f, 1, 1);
            return 3;                                        // ▟
        default: return 0;
    }
}

RowRuns build_row(const Cell* cells, int cols, const Palette& palette, int cursor_col,
                  bool cursor_on) {
    RowRuns row;
    if (!cells || cols <= 0) return row;
    row.text.reserve(size_t(cols));

    auto same_style = [](const TextRun& run, Color fg, Color background, FontWeight weight,
                         bool italic, bool underline, bool strike) {
        return same_color(run.color, fg) && same_color(run.background, background) &&
               run.weight == weight && run.italic == italic && run.underline == underline &&
               run.strikethrough == strike;
    };

    for (int c = 0; c < cols; ++c) {
        const Cell& cell = cells[c];
        if (cell.cont) continue;

        Color fg = cell.fg;
        Color bg = cell.bg;
        const bool cursor = cursor_on && c == cursor_col;
        if (cursor) {
            fg = cell.bg;
            bg = palette.cursor;
        }
        const Color background =
            (cursor || !same_color(bg, palette.bg)) ? bg : colors::transparent;
        const FontWeight weight =
            (cell.attrs & 1u) ? FontWeight::Bold : FontWeight::Regular;
        const bool italic = (cell.attrs & (1u << 1)) != 0;
        const bool underline = (cell.attrs & (1u << 2)) != 0;
        const bool strike = (cell.attrs & (1u << 4)) != 0;

        if (row.runs.empty() ||
            !same_style(row.runs.back(), fg, background, weight, italic, underline, strike)) {
            TextRun next;
            next.color = fg;
            next.background = background;
            next.weight = weight;
            next.italic = italic;
            next.underline = underline;
            next.strikethrough = strike;
            row.runs.push_back(std::move(next));
        }
        TextRun& run = row.runs.back();

        const int plan = box_plan(cell.ch);
        if (plan != 0) {
            row.text.push_back(' ');
            run.text.push_back(' ');
            row.boxes.push_back(BoxGlyph{c, 1, cell.ch, plan, fg});
        } else if (is_local_block(cell.ch)) {
            // Solid block/quadrant: engine geometry, not the font. This is what
            // keeps TUI logos and block bars joined with no seams (Innerta's
            // IsLocalBlock/BlockRects path).
            row.text.push_back(' ');
            run.text.push_back(' ');
            row.blocks.push_back(BlockGlyph{c, 1, cell.ch, fg});
        } else {
            const size_t before = row.text.size();
            append_utf8(row.text, cell.ch);
            for (int e = 0; e < cell.extra_count; ++e) {
                append_utf8(row.text, cell.extra[e]);
            }
            run.text.append(row.text, before, row.text.size() - before);
        }
    }

    return row;
}

} // namespace bamboo::terminal::cells