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

#include "diff_ui.hpp"

#include "../../logic/diff/diff_state.hpp"
#include "../../logic/editor_state.hpp"
#include "../../logic/syntax_style.hpp"

#include <bamboo/components/scroll/ScrollApi.hpp>
#include <bamboo/components/text/TextApi.hpp>
#include <bamboo/core/app.hpp>
#include <bamboo/ui/style.hpp>
#include <bamboo/ui/theme.hpp>

#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace bamboo::code_editor::ui::diff {

namespace {

using logic::DiffState;

struct Look {
    bool dark = true;
    Color bg{};
    Color text{};
    Color muted{};
    Color faint{};
    Color border{};
    Color header_bg{};
    Color hover{};
    Color gap_bg{};
    Color separator{};
    Color empty_bg{};
    Color selected{};
    Color selected_gutter{};
    Color selection{};
    Color accent{};
    Color on_accent{};
    Color add_line{};
    Color add_gutter{};
    Color add_word{};
    Color add_number{};
    Color add_bar{};
    Color add_count{};
    Color del_line{};
    Color del_gutter{};
    Color del_word{};
    Color del_number{};
    Color del_bar{};
    Color del_count{};
};

float luminance(Color c) {
    return (0.2126f * float(c.r) + 0.7152f * float(c.g) + 0.0722f * float(c.b)) / 255.0f;
}

Look make_look(const Theme& theme) {
    Look l;
    Color bg = theme.editor_bg.visible() ? theme.editor_bg : theme.bg;
    if (!bg.visible()) bg = rgb(0x1E1E1E);
    Color fg = theme.fg.visible() ? theme.fg : rgb(0xFFFFFF);
    l.dark = luminance(bg) < luminance(fg);
    const Color muted = theme.fg_muted.visible() ? theme.fg_muted : mix(bg, fg, 0.65f);
    const Color border = theme.border.visible() ? theme.border : mix(bg, fg, 0.18f);
    const Color raised = theme.surface_alt.visible()
                             ? theme.surface_alt
                             : (theme.surface.visible() ? theme.surface : mix(bg, fg, 0.08f));
    const Color success = theme.success.visible() ? theme.success : rgb(0x3FB950);
    const Color danger = theme.danger.visible() ? theme.danger : rgb(0xF85149);
    const Color selection_hue = rgb(0x58A6FF);
    l.bg = bg;
    l.text = fg;
    l.muted = muted;
    l.faint = mix(bg, muted, 0.70f);
    l.border = border;
    l.header_bg = mix(bg, raised, 0.65f);
    l.hover = with_alpha(fg, l.dark ? 0.06f : 0.035f);
    l.separator = mix(bg, fg, l.dark ? 0.05f : 0.02f);
    l.gap_bg = l.separator;
    l.empty_bg = mix(bg, fg, l.dark ? 0.03f : 0.025f);
    l.selected = mix(bg, selection_hue, l.dark ? 0.20f : 0.14f);
    l.selected_gutter = mix(bg, selection_hue, l.dark ? 0.32f : 0.26f);
    l.selection = with_alpha(selection_hue, 0.28f);
    l.accent = selection_hue;
    l.on_accent = theme.primary_fg.visible() ? theme.primary_fg : colors::white;
    l.add_line = mix(bg, success, l.dark ? 0.13f : 0.10f);
    l.add_gutter = mix(bg, success, l.dark ? 0.20f : 0.17f);
    l.add_word = mix(bg, success, l.dark ? 0.32f : 0.27f);
    l.add_number = mix(muted, success, 0.70f);
    l.add_bar = success;
    l.add_count = success;
    l.del_line = mix(bg, danger, l.dark ? 0.13f : 0.10f);
    l.del_gutter = mix(bg, danger, l.dark ? 0.20f : 0.17f);
    l.del_word = mix(bg, danger, l.dark ? 0.32f : 0.27f);
    l.del_number = mix(muted, danger, 0.70f);
    l.del_bar = danger;
    l.del_count = danger;
    return l;
}

constexpr const char* kChevronDown =
    R"SVG(<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 16 16"><path fill="currentColor" d="M3.47 5.47a.75.75 0 0 1 1.06 0L8 8.94l3.47-3.47a.75.75 0 1 1 1.06 1.06l-4 4a.75.75 0 0 1-1.06 0l-4-4a.75.75 0 0 1 0-1.06"/></svg>)SVG";
constexpr const char* kChevronUp =
    R"SVG(<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 16 16"><g transform="matrix(1 0 0 -1 0 16)"><path fill="currentColor" d="M3.47 5.47a.75.75 0 0 1 1.06 0L8 8.94l3.47-3.47a.75.75 0 1 1 1.06 1.06l-4 4a.75.75 0 0 1-1.06 0l-4-4a.75.75 0 0 1 0-1.06"/></g></svg>)SVG";
constexpr const char* kChevronAll =
    R"SVG(<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 16 16"><path fill="currentColor" d="M11.47 9.47a.75.75 0 1 1 1.06 1.06l-4 4a.75.75 0 0 1-1.06 0l-4-4a.75.75 0 1 1 1.06-1.06L8 12.94zM7.526 1.418a.75.75 0 0 1 1.004.052l4 4a.75.75 0 1 1-1.06 1.06L8 3.06 4.53 6.53a.75.75 0 1 1-1.06-1.06l4-4z"/></svg>)SVG";

std::string status_label(DiffFileStatus status) {
    switch (status) {
        case DiffFileStatus::Added: return "Added";
        case DiffFileStatus::Deleted: return "Deleted";
        case DiffFileStatus::Renamed: return "Renamed";
        case DiffFileStatus::Copied: return "Copied";
        case DiffFileStatus::Modified: break;
    }
    return {};
}

std::vector<TextRun> build_code_runs(DiffState& diff, uint32_t file_index, int side,
                                     uint32_t source_line, const std::string& text,
                                     const std::vector<std::pair<uint32_t, uint32_t>>* changes,
                                     Color word_bg, const Look& look, const Theme& theme) {
    std::vector<TextRun> runs;
    if (text.empty()) return runs;
    struct SynSeg {
        uint32_t start = 0;
        uint32_t end = 0;
        logic::SyntaxTokenStyle style{};
    };
    std::vector<SynSeg> syntax;
    if (file_index < diff.files.size()) {
        DiffState::FileState& fs = diff.files[file_index];
        DiffState::SideSyntax& syn = side == 0 ? fs.old_syntax : fs.new_syntax;
        if (source_line >= 1 && syn.ready && !syn.captures.empty() &&
            syn.buffer.line_count() >= source_line) {
            const uint32_t line_start = syn.buffer.line_start(source_line - 1);
            const uint32_t line_end = syn.buffer.line_end(source_line - 1);
            if (line_end > line_start) {
                const uint32_t line_len = line_end - line_start;
                auto add_span = [&](const logic::SyntaxEngine::CaptureSpan& span) {
                    if (span.end <= line_start || span.start >= line_end) return;
                    const uint32_t a =
                        span.start > line_start ? span.start - line_start : 0;
                    uint32_t b = span.end < line_end ? span.end - line_start : line_len;
                    b = std::min<uint32_t>(b, uint32_t(text.size()));
                    if (a >= b) return;
                    syntax.push_back({a, b, logic::syntax_style_for(span.name, theme)});
                };
                auto it = std::lower_bound(
                    syn.captures.begin(), syn.captures.end(), line_start,
                    [](const logic::SyntaxEngine::CaptureSpan& span, uint32_t value) {
                        return span.start < value;
                    });
                for (; it != syn.captures.end() && it->start < line_end; ++it) {
                    add_span(*it);
                }
                for (const auto& span : syn.multiline) {
                    if (span.start < line_start && span.end > line_start) add_span(span);
                }
            }
        }
    }
    const uint32_t size = uint32_t(text.size());
    std::vector<uint32_t> cuts{0, size};
    for (const SynSeg& seg : syntax) {
        cuts.push_back(std::min(seg.start, size));
        cuts.push_back(std::min(seg.end, size));
    }
    if (changes) {
        for (const auto& range : *changes) {
            cuts.push_back(std::min(range.first, size));
            cuts.push_back(std::min(range.second, size));
        }
    }
    std::sort(cuts.begin(), cuts.end());
    cuts.erase(std::unique(cuts.begin(), cuts.end()), cuts.end());
    for (size_t i = 0; i + 1 < cuts.size(); ++i) {
        const uint32_t a = cuts[i];
        const uint32_t b = cuts[i + 1];
        if (b <= a) continue;
        const SynSeg* best = nullptr;
        for (const SynSeg& seg : syntax) {
            if (seg.start <= a && b <= seg.end) {
                if (!best || (seg.end - seg.start) <= (best->end - best->start)) best = &seg;
            }
        }
        Color color = best ? best->style.color : look.text;
        if (!color.visible()) color = look.text;
        FontWeight weight = best ? best->style.weight : FontWeight::Regular;
        bool italic = best ? best->style.italic : false;
        bool changed = false;
        if (changes) {
            for (const auto& range : *changes) {
                if (range.first <= a && b <= range.second && range.second > range.first) {
                    changed = true;
                    break;
                }
            }
        }
        Color background = changed ? word_bg : colors::transparent;
        TextRun run;
        run.text = text.substr(a, b - a);
        run.color = color;
        run.weight = weight;
        run.italic = italic;
        run.background = background;
        if (!runs.empty() && runs.back().color.r == run.color.r &&
            runs.back().color.g == run.color.g && runs.back().color.b == run.color.b &&
            runs.back().color.a == run.color.a && runs.back().weight == run.weight &&
            runs.back().italic == run.italic &&
            runs.back().background.r == run.background.r &&
            runs.back().background.g == run.background.g &&
            runs.back().background.b == run.background.b &&
            runs.back().background.a == run.background.a) {
            runs.back().text += run.text;
        } else {
            runs.push_back(std::move(run));
        }
    }
    return runs;
}

} // namespace

Element build(Ui& ui, const CodeEditorProps& props, logic::EditorState& state) {
    if (!state.diff) return div();
    DiffState& diff = *state.diff;
    const Theme& theme = ui.theme();
    const float font_size = props.size > 0.0f ? props.size : 14.0f;
    const float line_height = font_size * 1.35f;
    diff.prepare(props.syntax_provider, props.syntax, line_height);
    const Look look = make_look(theme);
    const std::string family =
        props.font_family.empty() ? std::string("monospace") : props.font_family;
    const float advance = std::max(
        1.0f,
        txt::api::measure("0000000000", font_size, 0.0f, family, FontWeight::Regular).width /
            10.0f);
    const float small_size = std::max(10.0f, font_size - 1.5f);
    const float label_size = std::max(12.0f, font_size - 0.5f);

    auto num_w = [&](uint32_t digits) {
        return std::ceil(float(std::max<uint32_t>(3, digits)) * advance + 16.0f);
    };

    float needed_width = 0.0f;
    for (uint32_t f = 0; f < diff.files.size(); ++f) {
        const DiffState::FileState& fs = diff.files[f];
        const float nw = num_w(fs.digits);
        const float code_w = float(fs.max_columns) * advance + 12.0f + 24.0f;
        float file_needed = 0.0f;
        if (diff.mode == DiffViewMode::Unified) {
            file_needed = 3.0f + 2.0f * nw + code_w;
        } else {
            const int sole = diff.sole_side(f);
            const float half = 3.0f + nw + code_w;
            file_needed = sole >= 0 ? half : 2.0f * half + 1.0f;
        }
        needed_width = std::max(needed_width, file_needed);
    }
    const float view_w =
        diff.viewport_w > 1.0f ? diff.viewport_w : std::max(220.0f, ui.width() * 0.65f);
    const float view_h =
        diff.viewport_h > 1.0f ? diff.viewport_h : std::max(160.0f, ui.height() - 160.0f);
    const float row_width = std::max(view_w, needed_width);

    const std::string scroll_key = props.name + "::diff_scroll";
    const std::string focus_key = props.name;

    auto make_glyphs = [&](uint32_t file_index, int syntax_side, const DiffState::Cell& c,
                           Color word_bg) -> Element {
        Element code = div().flex_row().items_start().grow(1.0f).basis(px(0.0f))
                           .min_w(px(0.0f)).min_h(px(line_height)).h(px(line_height))
                           .pl(12.0f).pr(24.0f);
        if (c.present && c.text && !c.text->empty()) {
            std::vector<TextRun> runs =
                build_code_runs(diff, file_index, syntax_side, c.source_line, *c.text,
                                c.changes, word_bg, look, theme);
            Element glyphs = text(*c.text);
            if (!family.empty()) glyphs.font_family(family);
            glyphs.text_size(font_size)
                .leading(1.35f)
                .text_wrap(TextWrap::NoWrap)
                .text_color(look.text)
                .text_selectable(true);
            if (!runs.empty()) glyphs.text_runs(std::move(runs));
            code.child(std::move(glyphs));
        }
        if (c.present && c.no_newline) {
            Element eof = text("  No newline at end of file");
            if (!family.empty()) eof.font_family(family);
            eof.text_size(std::max(9.0f, font_size - 2.0f))
                .leading(1.35f)
                .text_wrap(TextWrap::NoWrap)
                .text_color(look.muted)
                .text_selectable(false);
            code.child(std::move(eof));
        }
        return code;
    };

    auto build_row = [&](uint32_t row_index) -> Element {
        const DiffState::Row& row = diff.rows[row_index];
        const uint32_t f = row.file;
        const DiffState::FileState& fs = diff.files[f];
        const float nw = num_w(fs.digits);
        const bool row_selected = diff.selected_row == int(row_index);

        if (row.kind == DiffState::RowKind::FileHeader) {
            Element wrap = div().flex_col().w(px(row_width)).h(px(diff.header_height))
                               .bg(look.header_bg).shrink(0.0f);
            wrap.child(div().w(px(row_width)).h(px(1.0f))
                           .bg(f > 0 ? look.border : look.header_bg).shrink(0.0f));
            Element inner = div().flex_row().items_center().w(px(row_width))
                                .grow(1.0f).basis(px(0.0f)).px(12.0f).gap(8.0f);
            std::string display_path = fs.file.path;
            if (!fs.file.old_path.empty() && fs.file.old_path != fs.file.path) {
                display_path = fs.file.old_path + " → " + fs.file.path;
            }
            Element path = text(display_path.empty() ? "(file)" : display_path);
            path.text_size(label_size).font_weight_num(600.0f).leading(1.2f)
                .text_color(look.text).text_selectable(false).ellipsis()
                .min_w(px(0.0f)).shrink(1.0f);
            inner.child(std::move(path));
            const std::string status = status_label(fs.file.status);
            if (!status.empty()) {
                Element st = text(status);
                Color col = look.muted;
                if (fs.file.status == DiffFileStatus::Added) col = look.add_count;
                else if (fs.file.status == DiffFileStatus::Deleted) col = look.del_count;
                st.text_size(small_size).font_weight_num(500.0f).leading(1.2f)
                    .text_color(col).text_selectable(false);
                inner.child(std::move(st));
            }
            inner.child(div().grow(1.0f).basis(px(0.0f)));
            if (fs.file.additions > 0) {
                Element adds = text("+" + std::to_string(fs.file.additions));
                if (!family.empty()) adds.font_family(family);
                adds.text_size(std::max(10.0f, font_size - 1.5f)).font_weight_num(500.0f)
                    .leading(1.2f).text_color(look.add_count).text_selectable(false);
                inner.child(std::move(adds));
            }
            if (fs.file.deletions > 0) {
                Element dels = text("−" + std::to_string(fs.file.deletions));
                if (!family.empty()) dels.font_family(family);
                dels.text_size(std::max(10.0f, font_size - 1.5f)).font_weight_num(500.0f)
                    .leading(1.2f).text_color(look.del_count).text_selectable(false);
                inner.child(std::move(dels));
            }
            wrap.child(std::move(inner));
            wrap.child(div().w(px(row_width)).h(px(1.0f)).bg(look.border).shrink(0.0f));
            return wrap;
        }

        if (row.kind == DiffState::RowKind::Note) {
            const char* message = "No changes";
            if (fs.file.binary) message = "Binary file not shown";
            else if (fs.file.status == DiffFileStatus::Renamed ||
                     fs.file.status == DiffFileStatus::Copied)
                message = "File moved without changes";
            else if (fs.file.status == DiffFileStatus::Added ||
                     fs.file.status == DiffFileStatus::Deleted)
                message = "Empty file";
            const uint32_t gi = 0;
            const float gap_gutter =
                diff.mode == DiffViewMode::Unified ? 3.0f + 2.0f * nw : 3.0f + nw;
            (void)gi;
            Element wrap = div().flex_row().items_center().w(px(row_width))
                               .h(px(diff.note_height)).bg(look.bg).shrink(0.0f);
            wrap.child(div().w(px(gap_gutter)).h(px(diff.note_height)).shrink(0.0f));
            Element msg = text(message);
            if (!family.empty()) msg.font_family(family);
            msg.text_size(small_size).leading(1.35f).text_color(look.muted)
                .text_selectable(false);
            Element content = div().flex_row().items_center().h(px(diff.note_height))
                                  .pl(12.0f).child(std::move(msg));
            wrap.child(std::move(content));
            return wrap;
        }

        if (row.kind == DiffState::RowKind::Gap) {
            const uint32_t gi = row.gap;
            uint32_t hidden_count = 0;
            const bool has_len = diff.hidden(f, gi, &hidden_count);
            const bool expandable = has_len && hidden_count > 0 && diff.expandable(f);
            const float gap_gutter =
                diff.mode == DiffViewMode::Unified ? 3.0f + 2.0f * nw : 3.0f + nw;
            const bool first = gi == 0;
            const bool last = gi >= fs.file.hunks.size();
            const uint32_t step = 20;
            Element row_el = div().flex_row().items_center().w(px(row_width))
                                 .h(px(diff.gap_height)).bg(look.separator).shrink(0.0f);
            if (expandable) {
                struct StepDef {
                    DiffState::Expand how;
                    const char* svg;
                };
                std::vector<StepDef> steps;
                if (first) steps.push_back({DiffState::Expand::Up, kChevronUp});
                else if (last) steps.push_back({DiffState::Expand::Down, kChevronDown});
                else if (hidden_count <= step)
                    steps.push_back({DiffState::Expand::All, kChevronAll});
                else {
                    steps.push_back({DiffState::Expand::Down, kChevronDown});
                    steps.push_back({DiffState::Expand::Up, kChevronUp});
                }
                const float btn_w = std::max(20.0f, gap_gutter - 2.0f);
                Element buttons = div().flex_col().w(px(gap_gutter))
                                      .h(px(diff.gap_height)).gap(2.0f)
                                      .bg(look.bg).shrink(0.0f);
                const float btn_h = steps.size() == 1
                                        ? diff.gap_height
                                        : (diff.gap_height - 2.0f) * 0.5f;
                for (const StepDef& sd : steps) {
                    Element btn = div().flex().items_center().justify_center()
                                      .w(px(btn_w)).h(px(btn_h))
                                      .bg(look.separator).shrink(0.0f);
                    Style bh = btn.style();
                    bh.bg = mix(look.separator, look.text, look.dark ? 0.08f : 0.04f);
                    btn.hover_style(bh);
                    btn.cursor(Cursor::Hand);
                    Element ic = div().size(px(16.0f), px(16.0f))
                                     .icon_svg(sd.svg).icon_tint(look.faint)
                                     .ignore_pointer();
                    btn.child(std::move(ic));
                    const auto how = sd.how;
                    btn.on_click([&ui, &diff, f, gi, how]() {
                        diff.expand(f, gi, how);
                        ui.request_repaint();
                    });
                    buttons.child(std::move(btn));
                }
                row_el.child(std::move(buttons));
            }
            const std::string words_text =
                hidden_count == 1 ? std::string("1 unmodified line")
                                  : std::to_string(hidden_count) + " unmodified lines";
            Element words = text(words_text);
            words.text_size(font_size).leading(1.35f).text_color(look.faint)
                .text_selectable(false);
            Element content = div().flex_row().items_center().grow(1.0f)
                                  .basis(px(0.0f)).min_w(px(0.0f))
                                  .h(px(diff.gap_height)).pl(12.0f).pr(12.0f);
            if (expandable) {
                Style wh = words.style();
                wh.text_color = look.text;
                words.hover_style(wh);
                words.cursor(Cursor::Hand);
                words.on_click([&ui, &diff, f, gi]() {
                    diff.expand_ends(f, gi);
                    ui.request_repaint();
                });
            }
            content.child(std::move(words));
            row_el.child(std::move(content));
            return row_el;
        }

        auto build_number = [&](const DiffState::Cell& c, int side, DiffLineKind kind,
                                bool selected, float width, Color gutter_bg) -> Element {
            Element cell = div().flex().items_center().justify_end().w(px(width))
                               .h(px(line_height)).pr(8.0f).bg(gutter_bg).shrink(0.0f)
                               .cursor(Cursor::Arrow);
            if (c.number > 0) {
                Element num = text(std::to_string(c.number));
                if (!family.empty()) num.font_family(family);
                Color col = selected ? look.text
                                     : (kind == DiffLineKind::Removed
                                            ? look.del_number
                                            : (kind == DiffLineKind::Added
                                                   ? look.add_number
                                                   : look.faint));
                num.text_size(font_size).leading(1.35f).text_wrap(TextWrap::NoWrap)
                    .text_color(col).text_selectable(false);
                cell.child(std::move(num));
            }
            if (c.present) {
                cell.cursor(Cursor::Hand);
                cell.on_click([&ui, &diff, row_index, side, focus_key]() {
                    diff.select_row(int(row_index), side);
                    ui.request_focus(focus_key);
                    ui.request_repaint();
                });
            }
            return cell;
        };

        if (diff.mode == DiffViewMode::Unified) {
            const DiffState::Cell old_cell = diff.cell(row_index, 0);
            const DiffState::Cell new_cell = diff.cell(row_index, 1);
            const bool has_old = old_cell.present;
            const bool has_new = new_cell.present;
            DiffLineKind kind = DiffLineKind::Context;
            const DiffState::Cell* main = nullptr;
            if (has_new) {
                main = &new_cell;
                kind = has_old ? DiffLineKind::Context : new_cell.kind;
            } else if (has_old) {
                main = &old_cell;
                kind = old_cell.kind;
            }
            if (!main) {
                return div().w(px(row_width)).h(px(line_height)).bg(look.bg).shrink(0.0f);
            }
            const bool selected = row_selected;
            const Color fill = selected ? look.selected
                                        : (kind == DiffLineKind::Removed
                                               ? look.del_line
                                               : (kind == DiffLineKind::Added ? look.add_line
                                                                              : look.bg));
            const Color gutter_fill =
                selected ? look.selected_gutter
                         : (kind == DiffLineKind::Removed
                                ? look.del_gutter
                                : (kind == DiffLineKind::Added ? look.add_gutter : look.bg));
            const Color bar_color =
                kind == DiffLineKind::Removed
                    ? look.del_bar
                    : (kind == DiffLineKind::Added ? look.add_bar : look.bg);
            int syntax_side = 1;
            if (kind == DiffLineKind::Removed) syntax_side = 0;
            else if (kind == DiffLineKind::Context && !fs.has_new_source &&
                     fs.has_old_source)
                syntax_side = 0;
            const Color word_bg =
                kind == DiffLineKind::Removed
                    ? look.del_word
                    : (kind == DiffLineKind::Added ? look.add_word : colors::transparent);
            Element row_el = div().flex_row().items_start().w(px(row_width))
                                 .h(px(line_height)).bg(fill).shrink(0.0f);
            row_el.child(div().w(px(3.0f)).h(px(line_height)).bg(bar_color).shrink(0.0f));
            row_el.child(build_number(old_cell, 0, kind, selected, nw, gutter_fill));
            row_el.child(build_number(new_cell, 1, kind, selected, nw, gutter_fill));
            row_el.child(make_glyphs(f, syntax_side, *main, word_bg));
            return row_el;
        }

        // Split mode
        auto build_half = [&](int side, float width) -> Element {
            const DiffState::Cell c = diff.cell(row_index, side);
            if (!c.present) {
                return div().w(px(width)).h(px(line_height)).bg(look.empty_bg).shrink(0.0f);
            }
            const DiffLineKind kind = c.kind;
            const bool selected = row_selected && diff.selected_side == side;
            const Color fill = selected ? look.selected
                                        : (kind == DiffLineKind::Removed
                                               ? look.del_line
                                               : (kind == DiffLineKind::Added ? look.add_line
                                                                              : look.bg));
            const Color gutter_fill =
                selected ? look.selected_gutter
                         : (kind == DiffLineKind::Removed
                                ? look.del_gutter
                                : (kind == DiffLineKind::Added ? look.add_gutter : look.bg));
            const Color bar_color =
                kind == DiffLineKind::Removed
                    ? look.del_bar
                    : (kind == DiffLineKind::Added ? look.add_bar : look.bg);
            const Color word_bg =
                kind == DiffLineKind::Removed
                    ? look.del_word
                    : (kind == DiffLineKind::Added ? look.add_word : colors::transparent);
            Element half = div().flex_row().items_start().w(px(width)).h(px(line_height))
                               .bg(fill).shrink(0.0f).clip();
            half.child(div().w(px(3.0f)).h(px(line_height)).bg(bar_color).shrink(0.0f));
            half.child(build_number(c, side, kind, selected, nw, gutter_fill));
            half.child(make_glyphs(f, side, c, word_bg));
            return half;
        };
        Element row_el = div().flex_row().items_stretch().w(px(row_width))
                             .h(px(line_height)).shrink(0.0f);
        const int sole = diff.sole_side(f);
        if (sole >= 0) {
            row_el.child(build_half(sole, row_width));
        } else {
            const float left_w = std::floor((row_width - 1.0f) * 0.5f);
            const float right_w = row_width - 1.0f - left_w;
            row_el.child(build_half(0, left_w));
            row_el.child(div().w(px(1.0f)).h(px(line_height)).bg(look.border).shrink(0.0f));
            row_el.child(build_half(1, right_w));
        }
        return row_el;
    };

    // ── Virtualized row window ─────────────────────────────────────────────
    const float scroll_y = std::max(0.0f, ui.scroll_offset(scroll_key));
    const float total_h = diff.row_tops.empty() ? 0.0f : diff.row_tops.back();
    size_t first_visible = 0;
    size_t last_visible = 0;
    if (!diff.rows.empty()) {
        auto it = std::upper_bound(diff.row_tops.begin(), diff.row_tops.end(), scroll_y);
        first_visible = it == diff.row_tops.begin() ? 0 : size_t(it - diff.row_tops.begin()) - 1;
        if (first_visible >= diff.rows.size()) first_visible = diff.rows.size() - 1;
        const float bottom = scroll_y + std::max(40.0f, view_h);
        last_visible = first_visible;
        while (last_visible < diff.rows.size() &&
               diff.row_tops[last_visible] < bottom) {
            ++last_visible;
        }
        if (last_visible > first_visible &&
            diff.row_tops[last_visible - 1] >= bottom && last_visible > 0) {
            // keep row containing bottom edge included
        }
        if (last_visible < first_visible + 1) last_visible = first_visible + 1;
        last_visible = std::min(last_visible, diff.rows.size());
    }
    constexpr size_t kOverscanRows = 24;
    const size_t first = first_visible > kOverscanRows ? first_visible - kOverscanRows : 0;
    const size_t last =
        std::min(diff.rows.size(), last_visible + kOverscanRows);

    Element list = div().flex_col().w(px(row_width)).shrink(0.0f);
    const float top_spacer = diff.row_tops.empty() || first >= diff.row_tops.size()
                                 ? 0.0f
                                 : diff.row_tops[first];
    if (top_spacer > 0.0f) {
        list.child(div().w(px(row_width)).h(px(top_spacer)).shrink(0.0f));
    }
    for (size_t i = first; i < last; ++i) {
        list.child(build_row(uint32_t(i)));
    }
    const float bottom_spacer =
        last < diff.row_tops.size() && !diff.row_tops.empty()
            ? std::max(0.0f, total_h - diff.row_tops[last])
            : 0.0f;
    if (bottom_spacer > 0.0f) {
        list.child(div().w(px(row_width)).h(px(bottom_spacer)).shrink(0.0f));
    }

    bamboo::scroll::ScrollProps scroll;
    scroll.key = scroll_key;
    scroll.axis = ScrollAxis::Both;
    scroll.reserve_space = false;
    Element viewport_el = bamboo::scroll::build(scroll);
    ScrollOptions scroll_options =
        props.scroll ? *props.scroll : default_editor_scroll_options();
    if (state.scroll_override) scroll_options = *state.scroll_override;
    scroll_options.enabled = true;
    scroll_options.axis = ScrollAxis::Both;
    scroll_options.reserve_space = false;
    viewport_el.scroll_options(scroll_options);
    viewport_el.cursor(Cursor::Arrow)
        .grow(1.0f).basis(px(0.0f)).min_h(px(0.0f)).min_w(px(0.0f)).full_width().bg(look.bg);
    viewport_el.virtualized(true)
        .virtual_row_height(line_height)
        .virtual_overscan_rows(24.0f);
    viewport_el.child(std::move(list));

    // ── Root ───────────────────────────────────────────────────────────────
    Element root = div().flex_col().size_full().bg(look.bg);
    const float base_radius = props.radius < 0.0f ? theme.radius_input : props.radius;
    const auto corner = [base_radius](float value) {
        return value < 0.0f ? base_radius : value;
    };
    root.rounded_tl(corner(props.radius_tl))
        .rounded_tr(corner(props.radius_tr))
        .rounded_br(corner(props.radius_br))
        .rounded_bl(corner(props.radius_bl));
    root.key(props.name);
    root.clip();
    root.focusable();
    root.on_layout([&diff, &ui](Rect rect) {
        const float vw = rect.w;
        const float vh = std::max(0.0f, rect.h);
        if (std::fabs(vw - diff.viewport_w) > 0.5f ||
            std::fabs(vh - diff.viewport_h) > 0.5f) {
            diff.viewport_w = vw;
            diff.viewport_h = vh;
            ui.schedule_after(0.0f, [&ui]() { ui.request_repaint(); });
        }
    });
    root.on_key([&ui, &diff, scroll_key, focus_key](int key, int action, int mods) -> bool {
        if (action != GLFW_PRESS && action != GLFW_REPEAT) return false;
        const bool command = (mods & GLFW_MOD_CONTROL) != 0 || (mods & GLFW_MOD_SUPER) != 0;
        if (command && key == GLFW_KEY_C) {
            const std::string text_selection = ui.selected_text();
            if (!text_selection.empty()) {
                ui.set_clipboard_text(text_selection);
                return true;
            }
            const std::string selected = diff.selected_text();
            if (selected.empty()) return false;
            ui.set_clipboard_text(selected);
            return true;
        }
        if (key == GLFW_KEY_ESCAPE) {
            if (diff.selected_row < 0) return false;
            diff.clear_selection();
            ui.request_repaint();
            return true;
        }
        if (key == GLFW_KEY_UP || key == GLFW_KEY_DOWN) {
            const int direction = key == GLFW_KEY_UP ? -1 : 1;
            int next = diff.selected_row;
            if (next < 0) {
                next = 0;
                if (direction < 0) next = int(diff.rows.size()) - 1;
            } else {
                next += direction;
            }
            auto selectable = [&](int index) {
                if (index < 0 || index >= int(diff.rows.size())) return false;
                const auto kind = diff.rows[size_t(index)].kind;
                return kind == DiffState::RowKind::Line ||
                       kind == DiffState::RowKind::Context ||
                       kind == DiffState::RowKind::Pair;
            };
            while (next >= 0 && next < int(diff.rows.size()) && !selectable(next)) {
                next += direction;
            }
            if (!selectable(next)) return true;
            diff.select_row(next, diff.selected_side);
            const float vh = diff.viewport_h > 1.0f ? diff.viewport_h : std::max(80.0f, ui.height() - 160.0f);
            const float top = diff.row_tops[size_t(next)];
            const float bottom = diff.row_tops[size_t(next) + 1];
            const float sy = ui.scroll_offset(scroll_key);
            if (top < sy) ui.set_scroll_offset(scroll_key, top);
            else if (bottom > sy + vh) ui.set_scroll_offset(scroll_key, bottom - vh);
            ui.request_focus(focus_key);
            ui.request_repaint();
            return true;
        }
        return false;
    });
    root.child(std::move(viewport_el));
    return root;
}

} // namespace bamboo::code_editor::ui::diff
