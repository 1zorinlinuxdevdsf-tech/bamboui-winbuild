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

// FolioRenderer · pixel-faithful recreation of the reference journal capture.
//
// Geometry, palette and typography were measured from the 1195x751 reference
// image: sidebar #171717 with a 250 px rail, main sheet #101010 starting on
// column 251, Arial-metric Liberation Sans text, and 18 px inline SVG glyphs.

#include "view.hpp"

#include "icons.hpp"

#include <string_view>

using namespace bamboo;

namespace {

// Palette sampled directly from the reference PNG.
constexpr uint32_t kSidebarBg = 0x171717;
constexpr uint32_t kSheetBg = 0x101010;
constexpr uint32_t kSheetEdge = 0x161616;
constexpr uint32_t kInk = 0xFFFFFF;
constexpr uint32_t kDateInk = 0xAEAEAE;
constexpr uint32_t kPlaceholderInk = 0x838383;

// The sheet starts one column inside the sidebar rail; the single blended
// column at x=250 is what the rounded sheet edge produces in the reference.
constexpr float kSidebarWidth = 250.0f;
constexpr float kSheetLeft = 251.0f;
constexpr float kSheetWidth = 944.0f;

Element place(Element e, float x, float y) {
    return e.absolute().left(x).top(y);
}

Element label(std::string_view value, float x, float y, float size, uint32_t color) {
    Element t = text(value)
                    .absolute()
                    .left(x)
                    .top(y)
                    .text_size(size)
                    .text_color(rgb(color))
                    .text_wrap(TextWrap::NoWrap);
    t.text_selectable(false);
    return t;
}

Element glyph(const char* svg, float x, float y, float w = 18.0f, float h = 18.0f) {
    Element e = div().absolute().left(x).top(y).w(px(w)).h(px(h));
    e.icon_svg(svg);
    e.icon_tint(rgb(kInk));
    return e;
}

} // namespace

Element bamboo_app_view(Ui& ui) {
    (void)ui;

    Element root = div().size_full().bg(rgb(kSidebarBg));

    // Main sheet: pure #101010 from x=251 to the right edge, with the single
    // semi-blended column at x=250 spanning rows 11..739.
    root.child(div()
                   .absolute()
                   .left(kSheetLeft)
                   .top(0.0f)
                   .w(px(kSheetWidth))
                   .h(pct(100.0f))
                   .bg(rgb(kSheetBg)));
    root.child(div()
                   .absolute()
                   .left(kSidebarWidth)
                   .top(11.0f)
                   .w(px(1.0f))
                   .h(px(729.0f))
                   .bg(rgb(kSheetEdge)));

    // ── Sidebar ────────────────────────────────────────────────────────────
    root.child(glyph(folio::icons::kPanelLeft, 23.0f, 15.0f));
    root.child(glyph(folio::icons::kSortNumbers, 175.0f, 15.0f));
    root.child(glyph(folio::icons::kPlus, 208.0f, 15.0f));

    root.child(glyph(folio::icons::kCalendar, 21.0f, 55.0f));
    root.child(label("Diario", 49.0f, 58.0f, 13.0f, kInk));

    root.child(glyph(folio::icons::kFolder, 21.0f, 95.0f));
    root.child(label("Cosas xd", 49.0f, 98.0f, 13.0f, kInk));

    root.child(glyph(folio::icons::kSettings, 21.0f, 717.0f));
    root.child(label("Ajustes", 49.0f, 719.0f, 13.0f, kInk));

    // ── Sheet header ───────────────────────────────────────────────────────
    root.child(glyph(folio::icons::kCalendarHeaderLeft, 268.0f, 14.0f));
    root.child(label("Diario", 293.0f, 16.0f, 14.0f, kInk));

    root.child(glyph(folio::icons::kChevronLeft, 951.0f, 15.0f));
    root.child(glyph(folio::icons::kCalendarHeaderRight, 986.0f, 15.0f));
    root.child(glyph(folio::icons::kChevronRight, 1021.0f, 15.0f));
    root.child(glyph(folio::icons::kPlus, 1054.0f, 15.0f));
    root.child(glyph(folio::icons::kSearch, 1088.0f, 15.0f));
    root.child(glyph(folio::icons::kEllipsis, 1123.0f, 15.0f));
    root.child(glyph(folio::icons::kAvatar, 1161.0f, 14.0f, 20.0f, 20.0f));

    // ── Journal page ───────────────────────────────────────────────────────
    root.child(label("Miércoles", 317.0f, 104.0f, 34.0f, kInk));
    root.child(label("16/12/2026", 317.0f, 155.0f, 16.0f, kDateInk));
    root.child(label("Escribe «/» para insertar contenido", 319.0f, 203.0f, 16.0f,
                     kPlaceholderInk));

    // The reference capture includes the I-beam pointer resting over the page.
    root.child(glyph(folio::icons::kIBeamCursor, 964.0f, 511.0f, 14.0f, 25.0f));

    return root;
}
