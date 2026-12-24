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

#include "viewport.hpp"

#include "../../logic/editor_state.hpp"

#include <bamboo/anim/Motion.hpp>
#include <bamboo/components/text/TextApi.hpp>
#include <bamboo/core/app.hpp>
#include <bamboo/ime/ImeService.hpp>
#include <bamboo/ime/ImeText.hpp>
#include <bamboo/ui/theme.hpp>

#include <algorithm>
#include <cmath>

namespace bamboo::code_editor::ui::viewport {

namespace {

constexpr float kLeading = 1.35f;
// The window only needs to cover the viewport plus overscan on both sides;
// the host rebuilds it as the scroll offset leaves the built span.
constexpr int kWindowLines = 84;

} // namespace

float line_height_for(float font_size) { return font_size * kLeading; }

Geometry geometry_for(Ui&, const CodeEditorProps& props, logic::EditorState& state) {
    Geometry geometry;
    geometry.line_height = line_height_for(props.size);
    const uint32_t total = state.buffer.line_count();
    const float digits = txt::api::measure(std::to_string(total), props.size, 0.0f,
                                             props.font_family, FontWeight::Regular)
                             .width;
    geometry.gutter_width = digits + 24.0f;
    state.gutter_width = geometry.gutter_width;
    state.pad_x = geometry.pad_x;
    return geometry;
}

float measure_prefix(std::string_view line, uint32_t byte_col, float font_size,
                     std::string_view font_family) {
    byte_col = std::min(byte_col, uint32_t(line.size()));
    if (byte_col == 0) return 0.0f;
    // Literal measure (no markdown parsing): the markdown overload strips
    // '*', '_' and backtick markers from its runs, which made editor bands
    // measured from comment lines fall short of the last glyphs.
    return txt::api::measure(line.substr(0, byte_col), font_size, 0.0f, font_family,
                             FontWeight::Regular, false)
        .width;
}

// Width of the first `byte_col` bytes shaped run by run with each decor
// run's own weight/italic, matching the glyph layout exactly.
float measure_prefix_runs(std::string_view line, uint32_t byte_col,
                          const std::vector<TextRun>& runs, float font_size,
                          std::string_view font_family) {
    if (byte_col == 0) return 0.0f;
    if (runs.empty()) return measure_prefix(line, byte_col, font_size, font_family);
    float width = 0.0f;
    uint32_t off = 0;
    for (const auto& run : runs) {
        if (off >= byte_col) break;
        const uint32_t take =
            std::min(byte_col, off + uint32_t(run.text.size())) - off;
        if (take > 0) {
            width += txt::api::measure(std::string_view(run.text).substr(0, take), font_size,
                                       0.0f, font_family, run.weight, run.italic)
                         .width;
        }
        off += uint32_t(run.text.size());
    }
    if (off < byte_col) {
        width += measure_prefix(line.substr(off), byte_col - off, font_size, font_family);
    }
    return width;
}

// Rendered line + runs with an inline IME preedit inserted at `local` byte
// offset. The preedit run carries Theme::ime_preedit color, underline and
// background so the code editor matches editable fields.
struct RenderLine {
    std::string text{};
    std::vector<TextRun> runs{};
    uint32_t preedit_begin = 0;
    uint32_t preedit_end = 0;
    bool has_preedit = false;
};

RenderLine render_line_with_preedit(std::string_view line,
                                    const std::vector<TextRun>& base, uint32_t local,
                                    const ime::ImePreedit& preedit,
                                    const Theme& theme) {
    RenderLine out;
    local = std::min(local, uint32_t(line.size()));
    out.text.reserve(line.size() + preedit.text.size());
    out.text.append(line.data(), local);
    out.preedit_begin = uint32_t(out.text.size());
    out.text += preedit.text;
    out.preedit_end = uint32_t(out.text.size());
    out.text.append(line.data() + local, line.size() - local);
    out.has_preedit = true;

    std::vector<TextRun> base_runs = base;
    bool covered = false;
    if (!base_runs.empty()) {
        size_t total = 0;
        for (const TextRun& r : base_runs) total += r.text.size();
        covered = total == line.size();
    }
    if (!covered) {
        base_runs.clear();
        if (!line.empty()) {
            TextRun plain;
            plain.text = std::string(line);
            base_runs.push_back(std::move(plain));
        }
    }
    auto append_range = [&](uint32_t a, uint32_t b) {
        uint32_t off = 0;
        for (const TextRun& r : base_runs) {
            const uint32_t r_end = off + uint32_t(r.text.size());
            if (r_end > a && off < b) {
                const uint32_t s = std::max(a, off) - off;
                const uint32_t e = std::min(b, r_end) - off;
                if (e > s) {
                    TextRun part = r;
                    part.text = r.text.substr(s, e - s);
                    out.runs.push_back(std::move(part));
                }
            }
            off = r_end;
            if (off >= b) break;
        }
    };
    append_range(0, local);
    TextRun pr;
    pr.text = preedit.text;
    pr.underline = true;
    pr.color = theme.ime_preedit.visible() ? theme.ime_preedit : theme.fg;
    if (theme.ime_preedit_background.visible()) {
        pr.background = theme.ime_preedit_background;
        pr.background_radius = 2.0f;
    }
    out.runs.push_back(std::move(pr));
    append_range(local, line.size());
    return out;
}

// Widest line of the whole document, independent of which virtual rows are
// currently built. In the mono editor the widest line wins on display
// columns; measure that line in the real font so proportional overrides stay
// close. Cached per revision + size + family so vertical scrolling / hover /
// caret repaints do no document scan.
float document_max_line_width(logic::EditorState& state, const CodeEditorProps& props) {
    const uint32_t rev = state.buffer.revision();
    if (state.doc_width_rev == rev && state.doc_width_size == props.size &&
        state.doc_width_family == props.font_family) {
        return state.doc_max_line_width;
    }
    const std::string& text = state.buffer.text();
    size_t best_start = 0, best_len = 0;
    uint32_t best_cols = 0;
    auto consider = [&](size_t start, size_t len) {
        uint32_t cols = 0;
        for (size_t i = start; i < start + len; ++i) {
            const unsigned char c = static_cast<unsigned char>(text[i]);
            if (c == '\t') cols += 4;
            else if ((c & 0xC0) != 0x80) ++cols;
        }
        if (cols > best_cols || (cols == best_cols && len > best_len)) {
            best_cols = cols;
            best_start = start;
            best_len = len;
        }
    };
    size_t line_start = 0;
    for (size_t i = 0; i < text.size(); ++i) {
        if (text[i] == '\n') {
            consider(line_start, i - line_start);
            line_start = i + 1;
        }
    }
    if (line_start < text.size() || text.empty()) consider(line_start, text.size() - line_start);
    float width = 0.0f;
    if (best_len > 0) {
        width = measure_prefix(std::string_view(text).substr(best_start, best_len), best_len,
                               props.size, props.font_family);
    }
    state.doc_width_rev = rev;
    state.doc_width_size = props.size;
    state.doc_width_family = props.font_family;
    state.doc_max_line_width = width;
    return width;
}

std::pair<Element, Element> build_columns(Ui& ui, const CodeEditorProps& props,
                                          logic::EditorState& state, const Theme& theme) {
    const Geometry geometry = geometry_for(ui, props, state);
    const float line_height = geometry.line_height;
    const uint32_t total = state.buffer.line_count();
    const std::string scroll_key = props.name + "::scroll";
    const float offset = std::max(0.0f, ui.scroll_offset(scroll_key));

    const long first_want = long(std::floor(offset / line_height)) - kOverscanLines;
    const uint32_t first = uint32_t(std::clamp(first_want, 0L, long(total) - 1));
    const uint32_t last = std::min(total, first + uint32_t(kWindowLines));
    const float top_spacer = float(first) * line_height;
    const float bottom_spacer = float(total - last) * line_height;

    // Decorations measure in the EDITOR font (never the UI default): guides
    // and match rects must land on the glyphs actually painted.
    logic::DecorationContext ctx{state.buffer, state.syntax, theme, state.selection,
                          state.effective_whitespace, props.size, props.font_family,
                          [font_size = props.size,
                           family = props.font_family](std::string_view s) {
                              return measure_prefix(s, uint32_t(s.size()), font_size, family);
                          }};
    for (auto& decoration : state.decorations) decoration->prepare(first, last, ctx);
    std::vector<logic::LineDecor> decors(last - first);
    for (auto& decoration : state.decorations) {
        for (uint32_t i = first; i < last; ++i) {
            decoration->decorate_line(i, decors[i - first], ctx);
        }
    }

    const uint32_t sel_start = state.selection.start();
    const uint32_t sel_end = state.selection.end();
    const uint32_t caret = state.selection.caret();
    const uint32_t caret_line = state.buffer.line_of_offset(caret);
    const bool focused = ui.surface_focused(props.name);
    const ime::ImePreedit* ime_preedit =
        (focused && ui.ime()) ? ui.ime()->preedit_for(props.name) : nullptr;
    const bool show_preedit =
        ime_preedit && ime_preedit->visible && !ime_preedit->text.empty();
    // Caret motion is data: the clip ids come from the component manifest's
    // "caret" and "caret_line" roles, so retuning them is editing the JSON.
    const bool caret_anim_on = props.caret_animation == CaretAnimation::Slide;
    const bool caret_line_anim_on =
        props.caret_line_animation == CaretLineAnimation::Slide;
    // A line jump owns both axes: with only the row animation enabled the
    // column player still runs so the caret can travel diagonally.
    const bool caret_x_on = caret_anim_on || caret_line_anim_on;
    const std::string_view caret_clip =
        caret_x_on ? ui.components().animation("code_editor", "caret")
                   : std::string_view{};
    const std::string_view caret_line_clip =
        caret_line_anim_on
            ? ui.components().animation("code_editor", "caret_line")
            : std::string_view{};
    const std::string caret_role = caret_x_on ? "caret:" + props.name : std::string{};
    const std::string caret_line_role =
        caret_line_anim_on ? "caret_line:" + props.name : std::string{};
    // Matches the generic text selection alpha (0.15): a tint, not a fill.
    const Color selection_bg{theme.primary.r, theme.primary.g, theme.primary.b, 38};

    // The gutter is chrome, not text: force the arrow even though the whole
    // editor is a focusable surface (which otherwise asks for an I-beam).
    Element gutter = div().flex_col().shrink(0.0f).w(px(geometry.gutter_width))
                         .cursor(Cursor::Arrow);
    gutter.child(div().h(px(kTopPad)));
    if (top_spacer > 0.0f) gutter.child(div().h(px(top_spacer)));
    for (uint32_t i = first; i < last; ++i) {
        Element row = div().flex_row().items_center().justify_end()
                          .h(px(line_height)).pr(12.0f);
        Element number = text(std::to_string(i + 1));
        if (!props.font_family.empty()) number.font_family(props.font_family);
        number.text_size(props.size)
            .leading(kLeading)
            .text_wrap(TextWrap::NoWrap)
            .text_color(i == caret_line && focused ? theme.fg : theme.fg_muted)
            .text_selectable(false);
        row.child(number);
        const std::string& suffix = decors[i - first].gutter_suffix;
        if (!suffix.empty()) {
            Element mark = text(suffix);
            mark.text_size(props.size)
                .leading(kLeading)
                .text_wrap(TextWrap::NoWrap)
                .text_color(theme.fg_muted)
                .text_selectable(false);
            row.child(mark);
        }
        gutter.child(row);
    }
    if (bottom_spacer > 0.0f) gutter.child(div().h(px(bottom_spacer)));

    // Keep glyphs and selection bands out of the rounded right corners: the
    // editor surface is rounded but the scroll clip is rectangular, so code
    // reaching the corner would paint over the radius while scrolling.
    const float base_radius = props.radius < 0.0f ? theme.radius_input : props.radius;
    const auto corner_radius = [base_radius](float value) {
        return value < 0.0f ? base_radius : value;
    };
    const float right_corner =
        std::max(corner_radius(props.radius_tr), corner_radius(props.radius_br));
    Element lines = div().flex_col().pl(geometry.pad_x).pr(right_corner);
    lines.style().position = PositionMode::Relative;
    // Keep the horizontal scroll extent pinned to the whole document even
    // though only the visible virtual rows are built. Otherwise scrolling
    // vertically changes the built window's widest line and the horizontal
    // scrollbar thumb visibly stretches/shrinks as lines enter/leave it.
    lines.min_w(px(geometry.pad_x + document_max_line_width(state, props) +
                   right_corner));

    // Bezier (Monaco-style) selection: one smoothed polygon over every
    // visible band, painted under the glyphs. Bands are collected here in
    // lines space; the overlay's local points are relative to its own
    // top-left at the bands' union.
    if (props.selection_bezier && sel_end > sel_start) {
        struct SelBand {
            float left, right, top, bottom;
        };
        std::vector<SelBand> bands;
        for (uint32_t i = first; i < last; ++i) {
            const std::string line_text_b = state.buffer.line_text(i);
            const uint32_t line_start_b = state.buffer.line_start(i);
            const uint32_t line_end_b = state.buffer.line_end(i);
            const uint32_t os = std::max(sel_start, line_start_b);
            const uint32_t oe = std::min(sel_end, line_end_b);
            if (oe <= os) continue;
            const auto& runs_b = decors[i - first].runs;
            const float bx = measure_prefix_runs(line_text_b, os - line_start_b, runs_b,
                                                 props.size, props.font_family);
            const float bw = measure_prefix_runs(line_text_b, oe - line_start_b, runs_b,
                                                 props.size, props.font_family) -
                             bx;
            if (bw <= 0.0f) continue;
            const float top = kTopPad + top_spacer + float(i - first) * line_height;
            bands.push_back(
                {geometry.pad_x + bx, geometry.pad_x + bx + bw, top, top + line_height});
        }
        if (!bands.empty()) {
            float minx = bands[0].left, miny = bands[0].top;
            float maxx = bands[0].right, maxy = bands[0].bottom;
            for (const auto& band : bands) {
                minx = std::min(minx, band.left);
                maxx = std::max(maxx, band.right);
                miny = std::min(miny, band.top);
                maxy = std::max(maxy, band.bottom);
            }
            std::vector<std::pair<float, float>> pts;
            auto push_pt = [&](float x, float y) { pts.push_back({x - minx, y - miny}); };
            const size_t N = bands.size();
            for (size_t idx = 0; idx < N; ++idx) {
                if (idx == 0) push_pt(bands[0].left, bands[0].top);
                push_pt(bands[idx].left, bands[idx].bottom);
                if (idx + 1 < N) push_pt(bands[idx + 1].left, bands[idx].bottom);
            }
            for (size_t idx = N; idx > 0; --idx) {
                const size_t iIdx = idx - 1;
                if (idx == N) push_pt(bands[N - 1].right, bands[N - 1].bottom);
                push_pt(bands[iIdx].right, bands[iIdx].top);
                if (iIdx > 0) push_pt(bands[iIdx - 1].right, bands[iIdx].top);
            }
            Element overlay = div().absolute().left(minx).top(miny)
                                  .w(px(maxx - minx)).h(px(maxy - miny));
            overlay.polygon_points(pts, selection_bg, 4.0f);
            lines.child(overlay);
        }
    }
    lines.child(div().h(px(kTopPad)));
    if (top_spacer > 0.0f) lines.child(div().h(px(top_spacer)));
    for (uint32_t i = first; i < last; ++i) {
        const std::string line_text = state.buffer.line_text(i);
        const uint32_t line_start = state.buffer.line_start(i);
        const uint32_t line_end = state.buffer.line_end(i);
        Element row = div().flex_row().h(px(line_height));
        row.style().position = PositionMode::Relative;

        const logic::LineDecor& decor = decors[i - first];
        std::string rendered_line{};
        std::vector<TextRun> rendered_runs{};
        std::string_view render_text = line_text;
        const std::vector<TextRun>* render_runs = &decor.runs;
        bool line_preedit = false;
        uint32_t preedit_local = 0;
        if (show_preedit && i == caret_line) {
            preedit_local = std::min(caret - line_start, uint32_t(line_text.size()));
            RenderLine rendered =
                render_line_with_preedit(line_text, decor.runs, preedit_local,
                                         *ime_preedit, theme);
            rendered_line = std::move(rendered.text);
            rendered_runs = std::move(rendered.runs);
            render_text = rendered_line;
            render_runs = &rendered_runs;
            line_preedit = true;
        }
        auto map_render_offset = [&](uint32_t original_local) -> uint32_t {
            if (!line_preedit) return original_local;
            if (original_local <= preedit_local) return original_local;
            return original_local + uint32_t(ime_preedit->text.size());
        };
        for (const auto& vline : decor.vlines) {
            Element guide = div().absolute().left(vline.x).top(0.0f)
                                 .w(px(1.0f)).h(px(line_height)).bg(vline.color);
            row.child(guide);
        }
        for (const auto& rect : decor.rects) {
            Element bg = div().absolute().left(rect.x).top(0.0f)
                              .w(px(rect.w)).h(px(line_height)).bg(rect.color);
            row.child(bg);
        }

        if (!props.selection_bezier && sel_end > sel_start) {
            const uint32_t os = std::max(sel_start, line_start);
            const uint32_t oe = std::min(sel_end, line_end);
            if (oe > os) {
                const uint32_t os_local =
                    map_render_offset(os - line_start);
                const uint32_t oe_local =
                    map_render_offset(oe - line_start);
                const float bx = measure_prefix_runs(render_text, os_local, *render_runs,
                                                     props.size, props.font_family);
                const float bw = measure_prefix_runs(render_text, oe_local, *render_runs,
                                                     props.size, props.font_family) -
                                 bx;
                if (bw > 0.0f) {
                    Element band = div().absolute().left(bx).top(0.0f)
                                        .w(px(bw)).h(px(line_height)).bg(selection_bg);
                    row.child(band);
                }
            }
        }

        Element glyphs = text(render_text.empty() ? std::string(" ") : std::string(render_text));
        if (!props.font_family.empty()) glyphs.font_family(props.font_family);
        glyphs.text_size(props.size)
            .leading(kLeading)
            .text_wrap(TextWrap::NoWrap)
            .text_color(theme.fg)
            .text_selectable(false);
        if (!render_runs->empty()) glyphs.text_runs(*render_runs);
        row.child(glyphs);

        // Whitespace markers come from WhitespaceDecoration as data; the
        // painter only draws them. Dots are analytic circles (not rounded
        // boxes) whose diameter and position are snapped to device pixels:
        // every dot in a line is then pixel-identical, and none looks bigger
        // than its neighbour because of a fractional advance or zoom.
        const float dpi = std::max(0.25f, ui.scale());
        auto snap = [dpi](float value) { return std::round(value * dpi) / dpi; };
        const float dot_diameter = std::max(
            2.0f / dpi, snap(std::clamp(line_height * 0.14f, 1.5f, 4.0f)));
        for (const auto& marker : decor.markers) {
            if (marker.tab) {
                const float mid = line_height * 0.5f;
                const float line_h = std::max(1.0f / dpi, snap(1.0f));
                const float line_w = std::max(1.0f / dpi, snap(marker.w - 4.0f));
                row.child(div().absolute().left(snap(marker.x + 1.0f))
                             .top(snap(mid - line_h * 0.5f))
                             .w(px(line_w)).h(px(line_h)).bg(marker.color));
                Element head = div().absolute().left(snap(marker.x + marker.w - 3.5f))
                                    .top(snap(mid - 2.0f)).w(px(4.0f)).h(px(4.0f));
                head.polygon_points({{0.0f, 0.0f}, {4.0f, 2.0f}, {0.0f, 4.0f}}, marker.color);
                row.child(std::move(head));
            } else {
                ShapePaint circle;
                circle.kind = ShapeKind::Circle;
                circle.fill = marker.color;
                const float left = snap(marker.x + (marker.w - dot_diameter) * 0.5f);
                const float top = snap((line_height - dot_diameter) * 0.5f);
                row.child(div().absolute().left(left).top(top)
                             .w(px(dot_diameter)).h(px(dot_diameter)).shape(circle));
            }
        }

        // Diagnostic/search underlines: one analytic SDF instance per span.
        // A dotted/wavy span used to become one node per dot (or a polygon
        // with thousands of points), which made long diagnostics lag while
        // typing; the shader now draws the pattern from the box width.
        for (const auto& u : decor.underlines) {
            const float uw = std::max(2.0f, u.w);
            ShapePaint stroke;
            stroke.kind = ShapeKind::Underline;
            stroke.fill = u.color;
            stroke.thickness = 1.1f;
            stroke.sides = int(u.style);
            row.child(div().absolute().left(snap(u.x))
                         .top(snap(line_height - 6.0f))
                         .w(px(uw)).h(px(6.0f)).shape(stroke));
        }

        lines.child(row);
    }

    // Caret overlay. The players are sampled on EVERY build (not only while
    // the blink paints the bar) so a hidden caret still keeps its targets in
    // sync; otherwise the first Backspace after typing would animate from a
    // stale column. The bar is only attached when the blink is on.
    if (caret_line >= first && caret_line < last) {
        const std::string caret_text = state.buffer.line_text(caret_line);
        const uint32_t caret_start = state.buffer.line_start(caret_line);
        const auto& caret_runs = decors[caret_line - first].runs;
        uint32_t caret_column = caret - caret_start;
        float cx = measure_prefix_runs(caret_text, caret_column, caret_runs,
                                       props.size, props.font_family);
        if (show_preedit) {
            const uint32_t caret_local =
                std::min(caret - caret_start, uint32_t(caret_text.size()));
            const uint32_t pcursor = std::min(
                ime_preedit->cursor, uint32_t(ime_preedit->text.size()));
            cx = measure_prefix_runs(caret_text, caret_local, caret_runs,
                                     props.size, props.font_family) +
                 measure_prefix(ime_preedit->text, pcursor, props.size,
                                props.font_family);
        }
        const bool had_caret = state.caret_anim_valid;
        const bool same_line = had_caret && state.caret_anim_line == caret_line;
        const bool line_slide = caret_line_anim_on && !caret_line_clip.empty();
        if (caret_x_on && !caret_clip.empty()) {
            const AnimStep step =
                ui.anim().play("code_editor", caret_role, caret_clip, cx);
            // Both animations are independent and can be active together:
            //   - same line + column animation  -> smooth horizontal travel
            //     (typing, Backspace, arrows, clicks), like VS Code;
            //   - line change + line animation  -> the column player runs too,
            //     so the caret travels diagonally.
            const bool animate_column =
                had_caret &&
                ((same_line && caret_anim_on) || (!same_line && line_slide));
            if (animate_column) cx = std::max(0.0f, step.t());
            else ui.anim().snap(step.key(), cx);
        }
        // Document-space y: the position stays correct if the viewport
        // scrolls while the caret is travelling. The animated value is the
        // node's top directly, so no paint transform is needed.
        float caret_y = float(caret_line) * line_height + kTopPad + 3.0f;
        if (line_slide) {
            const AnimStep step = ui.anim().play("code_editor", caret_line_role,
                                                 caret_line_clip, caret_y);
            if (!had_caret) ui.anim().snap(step.key(), caret_y);
            else caret_y = step.t();
        }
        state.caret_anim_valid = true;
        state.caret_anim_line = caret_line;
        if (focused && ui.caret_visible()) {
            // lines has the editor's left padding; absolute children start at
            // its padding box, so the caret needs the same pad the selection
            // overlay uses (without it the bar sits one character behind).
            Element caret_bar =
                div().absolute().left(cx + geometry.pad_x).top(caret_y)
                    .w(px(2.0f)).h(px(std::max(2.0f, line_height - 6.0f))).bg(theme.fg);
            const std::string_view caret_loop_clip =
                ui.components().animation("code_editor", "caret_loop");
            if (!caret_loop_clip.empty()) {
                anim::motion_loop(ui, caret_bar, "code_editor",
                                  "caret_loop:" + props.name, caret_loop_clip);
            }
            lines.child(caret_bar);
        }
    } else {
        // The caret left the built window (scroll jump): the next visible
        // draw must land, not travel from an unrelated old position.
        state.caret_anim_valid = false;
    }

    if (bottom_spacer > 0.0f) lines.child(div().h(px(bottom_spacer)));
    // Blank space below the last line, like every editor: the caret can sit
    // on the final line without being flush with the bottom edge, and the
    // view can scroll a bit past the end (rounded corners stay clean).
    lines.child(div().h(px(line_height * kBottomPadLines)));

    return {gutter, lines};
}

} // namespace bamboo::code_editor::ui::viewport
