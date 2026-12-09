#include "viewport.hpp"

#include "../../logic/editor_state.hpp"

#include <bamboo/components/text/TextApi.hpp>
#include <bamboo/core/app.hpp>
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
    logic::DecorationContext ctx{state.buffer, state.syntax, theme, state.selection, props.size,
                          props.font_family,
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
    // Matches the generic text selection alpha (0.15): a tint, not a fill.
    const Color selection_bg{theme.primary.r, theme.primary.g, theme.primary.b, 38};

    Element gutter = div().flex_col().shrink(0.0f).w(px(geometry.gutter_width));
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

    Element lines = div().flex_col().pl(geometry.pad_x);
    lines.style().position = PositionMode::Relative;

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
                const float bx = measure_prefix_runs(line_text, os - line_start, decor.runs,
                                                     props.size, props.font_family);
                const float bw = measure_prefix_runs(line_text, oe - line_start, decor.runs,
                                                     props.size, props.font_family) -
                                 bx;
                if (bw > 0.0f) {
                    Element band = div().absolute().left(bx).top(0.0f)
                                        .w(px(bw)).h(px(line_height)).bg(selection_bg);
                    row.child(band);
                }
            }
        }

        Element glyphs = text(line_text.empty() ? " " : line_text);
        if (!props.font_family.empty()) glyphs.font_family(props.font_family);
        glyphs.text_size(props.size)
            .leading(kLeading)
            .text_wrap(TextWrap::NoWrap)
            .text_color(theme.fg)
            .text_selectable(false);
        if (!decor.runs.empty()) glyphs.text_runs(decor.runs);
        row.child(glyphs);

        if (focused && caret_line == i) {
            const uint32_t col = caret - line_start;
            const float cx = measure_prefix_runs(line_text, col, decor.runs, props.size,
                                                 props.font_family);
            Element caret_bar = div().absolute().left(cx).top(3.0f)
                                     .w(px(2.0f)).h(px(std::max(2.0f, line_height - 6.0f)))
                                     .bg(theme.fg);
            row.child(caret_bar);
        }
        lines.child(row);
    }
    if (bottom_spacer > 0.0f) lines.child(div().h(px(bottom_spacer)));

    return {gutter, lines};
}

} // namespace bamboo::code_editor::ui::viewport
