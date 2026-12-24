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
#include <bamboo/components/terminal/TerminalTypes.hpp>
#include <bamboo/ui/text_run.hpp>

#include <cstdint>
#include <string>
#include <vector>

namespace bamboo::terminal::cells {

// A box-drawing cell that the view paints as geometry instead of a glyph.
// `plan` is the same bit layout InnertaEngine uses:
//   bits 0..3 = up/down/left/right, 0x10 = heavy, 0x20 = double.
struct BoxGlyph {
    int col = 0;
    int width = 1;
    uint32_t codepoint = 0;
    int plan = 0;
    Color color = colors::white;
};

// A block/quadrant element (U+2580..U+259F, except the shade characters) that
// the view paints as exact cell geometry instead of a font glyph. `rects` are
// fractions of the cell (0..1) filled in order; see block_rects().
struct BlockGlyph {
    int col = 0;
    int width = 1;
    uint32_t codepoint = 0;
    Color color = colors::white;
};

struct RowRuns {
    std::string text{};
    std::vector<TextRun> runs{};
    std::vector<BoxGlyph> boxes{};
    std::vector<BlockGlyph> blocks{};
};

// Turns one visible grid row into the text runs the normal text renderer
// consumes. Contiguous equal-style cells share one run (one background fill),
// continuation cells are skipped (the wide glyph already covers them), and
// box-drawing cells become spaces plus a BoxGlyph. The cursor cell is painted
// by swapping fg/bg inside the run, which needs no overlay node.
RowRuns build_row(const Cell* cells, int cols, const Palette& palette, int cursor_col,
                  bool cursor_on);

// Geometry plan for a box-drawing codepoint, 0 when the glyph is not drawn as
// geometry (diagonals keep their font glyph).
int box_plan(uint32_t codepoint);

// Block/quadrant elements the engine fills itself (Innerta's IsLocalBlock):
// U+2580..U+259F without the three shade characters (those stay as font
// glyphs). Drawing them as exact cell fractions is what makes TUI logos solid.
bool is_local_block(uint32_t codepoint);

// Up to four rectangles, each {x0, y0, x1, y1} in 0..1 cell coordinates.
// Returns 0 for a codepoint that is not a local block.
int block_rects(uint32_t codepoint, float rects[4][4]);

} // namespace bamboo::terminal::cells