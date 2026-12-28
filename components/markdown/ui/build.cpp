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

// The reading renderer: document assembly, paragraph/inline nodes, lists,
// details, properties, footnotes, outline, editing/virtualization glue and
// link routing. Chrome is never selectable; stable block ids key UI state.

#include "MarkdownUi.hpp"

#include <bamboo/ui/cursor.hpp>
#include <bamboo/components/tooltip/TooltipApi.hpp>
#include "../syntax/unicode.hpp"

#include <algorithm>
#include <cmath>
#include <memory>

namespace bamboo::markdown::ui {

namespace {

Color or_color(Color value, Color fallback) { return value.visible() ? value : fallback; }

float heading_size(const Ctx& ctx, int level) {
    const int i = std::clamp(level, 1, 6) - 1;
    return ctx.size * ctx.props.typography.heading_scale[size_t(i)];
}

float heading_bottom(const Ctx& ctx, int level) {
    return level <= 2 ? ctx.size * 0.35f : ctx.size * 0.2f;
}

Element check_glyph(const Ctx& ctx, bool done) {
    static constexpr const char* kCheck =
        "<svg xmlns=\"http://www.w3.org/2000/svg\" viewBox=\"0 0 24 24\" fill=\"none\" "
        "stroke=\"currentColor\" stroke-width=\"3.2\" stroke-linecap=\"round\" "
        "stroke-linejoin=\"round\"><path d=\"M4 12.5 9.5 18 20 6.5\"/></svg>";
    Element box = div()
                      .size(px(16.0f), px(16.0f))
                      .rounded(4.0f)
                      .border(1.0f, done ? ctx.theme.primary : ctx.border)
                      .bg(done ? ctx.theme.primary : colors::transparent);
    if (done) {
        box.child(div().size_full().p(2.0f).icon_svg(kCheck).icon_tint(ctx.theme.primary_fg));
    }
    return box;
}

Element task_cell(Ctx& ctx, const Block& item) {
    const std::string key = ctx.block_state("task", item);
    const bool done = ctx.task_state(item, item.task == 1);
    Element cell = div().w(px(22.0f)).pt(ctx.size * 0.2f).shrink(0.0f).items_start();
    Element box = check_glyph(ctx, done);
    Ui* ui = &ctx.ui;
    TaskEvent event;
    event.checked = !done;
    event.offset = item.task_offset;
    event.block_id = item.stable_id;
    for (const Block& child : item.children) {
        if (child.kind == BlockKind::Paragraph) {
            event.text = plain_text(child.inlines);
            break;
        }
    }
    auto handler = ctx.props.on_task_toggle;
    box.cursor(Cursor::Hand).on_click([ui, key, done, handler, event]() {
        ui->state().set_int(key, done ? 0 : 1);
        if (handler) handler(event);
        ui->request_repaint();
    });
    cell.child(std::move(box));
    return cell;
}

bool contains_inline_kind(const std::vector<Inline>& inlines, InlineKind kind) {
    for (const Inline& n : inlines) {
        if (n.kind == kind) return true;
        if (contains_inline_kind(n.children, kind)) return true;
    }
    return false;
}

bool has_footnote_refs(const std::vector<Inline>& inlines) {
    return contains_inline_kind(inlines, InlineKind::FootnoteRef);
}

void collect_footnote_labels(const std::vector<Inline>& inlines, std::vector<std::string>& labels) {
    for (const Inline& n : inlines) {
        if (n.kind == InlineKind::FootnoteRef) {
            if (std::find(labels.begin(), labels.end(), n.text) == labels.end()) {
                labels.push_back(n.text);
            }
        }
        collect_footnote_labels(n.children, labels);
    }
}

void collect_inline_titles(const std::vector<Inline>& inlines,
                           std::map<std::string, std::string, std::less<>>& titles) {
    for (const Inline& n : inlines) {
        if ((n.kind == InlineKind::Link || n.kind == InlineKind::Image) && !n.title.empty()) {
            titles.try_emplace(n.href, n.title);
        }
        collect_inline_titles(n.children, titles);
    }
}

void collect_block_titles(const std::vector<Block>& blocks,
                          std::map<std::string, std::string, std::less<>>& titles) {
    for (const Block& b : blocks) {
        collect_inline_titles(b.inlines, titles);
        for (const auto& row : b.rows) {
            for (const TableCell& cell : row) collect_inline_titles(cell.content, titles);
        }
        collect_block_titles(b.children, titles);
    }
}

Element make_caret_indicator(const Ctx& ctx, float size) {
    if (!ctx.props.streaming) return {};
    const StreamingCaretMode mode = ctx.props.streaming_caret;
    if (mode == StreamingCaretMode::None) return {};
    const Color caret_color = ctx.props.streaming_color.visible()
                                  ? ctx.props.streaming_color
                                  : ctx.theme.primary;
    if (mode == StreamingCaretMode::Svg) {
        if (ctx.props.streaming_svg.empty()) return {};
        float h = ctx.props.streaming_svg_height > 0.0f
                      ? ctx.props.streaming_svg_height
                      : (ctx.props.streaming_svg_width > 0.0f ? ctx.props.streaming_svg_width
                                                              : size * 1.2f);
        float w = ctx.props.streaming_svg_width > 0.0f ? ctx.props.streaming_svg_width : h;
        Element indicator = div().size(px(w), px(h)).absolute().left(0.0f).top(0.0f)
                                .ignore_pointer().icon_svg(ctx.props.streaming_svg)
                                .icon_tint(caret_color);
        return indicator;
    }
    Element indicator = text("\u258D");
    indicator.text_size(size).font_family(ctx.family).text_color(caret_color)
        .leading(ctx.line_height).text_wrap(TextWrap::NoWrap)
        .text_selectable(false).disable_cursor(Cursor::IBeam)
        .ignore_pointer().absolute().left(0.0f).top(0.0f);
    return indicator;
}

Element attach_paragraph_caret(Ctx& ctx, Element el, float size) {
    if (!ctx.props.streaming) return el;
    const StreamingCaretMode mode = ctx.props.streaming_caret;
    if (mode == StreamingCaretMode::None) return el;
    if (mode == StreamingCaretMode::Svg && ctx.props.streaming_svg.empty()) return el;
    Element indicator = make_caret_indicator(ctx, size);
    if (!indicator.valid()) return el;
    Element wrap = col().w(pct(100.0f));
    wrap.child(el);
    const NodeId text_id = el.id();
    const NodeId caret_id = indicator.id();
    wrap.child(std::move(indicator));
    const float gap = mode == StreamingCaretMode::Svg ? 3.0f : 1.0f;
    wrap.on_layout([text_id, caret_id, gap](Rect wrap_rect) {
        Frame& frame = bamboo::detail::frame();
        const Node& text_node = frame.node(text_id);
        Node& caret_node = frame.node(caret_id);
        const float caret_w = caret_node.rect.w;
        const float caret_h = caret_node.rect.h;
        float x = (text_node.rect.x - wrap_rect.x) + text_node.text_last_line_x +
                  text_node.text_last_line_w + gap;
        float y = (text_node.rect.y - wrap_rect.y) + text_node.text_last_line_y +
                  std::max(0.0f, (text_node.text_last_line_h - caret_h) * 0.5f);
        x = std::clamp(x, 0.0f, std::max(0.0f, wrap_rect.w - caret_w));
        y = std::clamp(y, 0.0f, std::max(0.0f, wrap_rect.h - caret_h));
        caret_node.rect.x = wrap_rect.x + x;
        caret_node.rect.y = wrap_rect.y + y;
    });
    return wrap;
}

Element wrap_block_caret(Ctx& ctx, Element el, float size) {
    if (!ctx.props.streaming || ctx.props.streaming_caret == StreamingCaretMode::None) return el;
    if (ctx.props.streaming_caret == StreamingCaretMode::Svg && ctx.props.streaming_svg.empty()) {
        return el;
    }
    Element indicator = make_caret_indicator(ctx, size);
    if (!indicator.valid()) return el;
    Element wrap = col().w(pct(100.0f));
    wrap.child(el);
    indicator.right(0.0f).bottom(0.0f);
    wrap.child(std::move(indicator));
    return wrap;
}

Element wrap_ref_anchors(Ctx& ctx, Element el, const std::vector<Inline>& inlines) {
    if (!has_footnote_refs(inlines)) return el;
    std::vector<std::string> labels;
    collect_footnote_labels(inlines, labels);
    Element wrap = col().w(pct(100.0f)).gap(0.0f);
    wrap.child(el);
    for (const std::string& label : labels) {
        Element anchor = div().absolute().top(0.0f).left(0.0f).size(px(0.0f), px(0.0f))
                             .allow_overlap().key(ctx.anchor_key("fnref-" + label));
        wrap.child(std::move(anchor));
    }
    return wrap;
}

Element paragraph_text_math(Ctx& ctx, const std::vector<Inline>& inlines, float size,
                            FontWeight weight, Color color, bool selectable, bool caret,
                            float weight_num) {
    Element row_el = row().w(pct(100.0f)).wrap().items_center();
    Inherit style;
    style.weight = weight;
    style.weight_num = weight_num;
    std::vector<Inline> segment;
    auto flush = [&] {
        if (segment.empty()) return;
        std::vector<TextRun> runs;
        std::string plain;
        collect_runs(ctx, segment, style, runs, plain);
        Element el = text(plain);
        if (!runs.empty()) el.text_runs(std::move(runs));
        el.text_size(size).font_family(ctx.family).text_color(color).leading(ctx.line_height)
            .text_selectable(selectable && ctx.props.selectable);
        if (!(selectable && ctx.props.selectable)) el.disable_cursor(Cursor::IBeam);
        row_el.child(std::move(el));
        segment.clear();
    };
    for (const Inline& n : inlines) {
        if (n.kind == InlineKind::Math) {
            flush();
            Element custom = ctx.props.render_math(ctx.ui, MathInfo{n.text, false});
            if (custom.valid()) {
                row_el.child(std::move(custom));
            } else {
                segment.push_back(n);
                flush();
            }
        } else {
            segment.push_back(n);
        }
    }
    flush();
    if (caret) return attach_paragraph_caret(ctx, row_el, size);
    return row_el;
}

} // namespace

void attach_link_title_tooltip(Ctx& ctx, Element el, const std::vector<Inline>& inlines) {
    if (!el.valid()) return;
    std::map<std::string, std::string, std::less<>> titles;
    collect_inline_titles(inlines, titles);
    if (titles.size() != 1) return;
    const std::string& title = titles.begin()->second;
    if (title.empty()) return;
    tooltip::TooltipProps tip;
    tip.value = title;
    tip.size = ctx.size * 0.8f;
    tip.compact = true;
    tooltip::attach(ctx.ui, el, tip, 0.0f, 8.0f);
}

Element paragraph_text(Ctx& ctx, const std::vector<Inline>& inlines, float size, FontWeight weight,
                       Color color, bool selectable, bool caret, float weight_num) {
    if (ctx.props.render_math && contains_inline_kind(inlines, InlineKind::Math)) {
        return paragraph_text_math(ctx, inlines, size, weight, color, selectable, caret, weight_num);
    }
    Inherit style;
    style.weight = weight;
    style.weight_num = weight_num;
    std::vector<TextRun> runs;
    std::string plain;
    collect_runs(ctx, inlines, style, runs, plain);
    Element el = text(plain);
    if (!runs.empty()) el.text_runs(std::move(runs));
    el.text_size(size);
    el.font_family(ctx.family);
    el.text_color(color);
    el.leading(ctx.line_height);
    el.text_selectable(selectable && ctx.props.selectable);
    if (!(selectable && ctx.props.selectable)) el.disable_cursor(Cursor::IBeam);
    if (!caret || !ctx.props.streaming) {
        attach_link_title_tooltip(ctx, el, inlines);
        return el;
    }
    return attach_paragraph_caret(ctx, el, size);
}

Element list_block(Ctx& ctx, const Block& b, int depth) {
    Element list = col().w(pct(100.0f)).gap(b.tight ? ctx.size * 0.18f : ctx.size * 0.45f);
    const float size = ctx.size;
    long long number = b.start;
    int max_digits = 1;
    {
        long long max_num = b.start + std::max(0, int(b.children.size()) - 1);
        long long v = std::max(1LL, std::llabs(max_num));
        max_digits = 1;
        while (v >= 10) {
            v /= 10;
            ++max_digits;
        }
    }
    const float marker_width = b.ordered
                                   ? std::max(size * 1.1f,
                                              float(max_digits + 1) * size * 0.62f + size * 0.25f)
                                   : std::max(size * 1.1f, size * 1.0f);
    static constexpr const char* kBullets[] = {"\u2022", "\u25E6", "\u25AA"};
    const int bullet_level = std::max(0, (b.container_depth > 0 ? b.container_depth - 1 : depth));
    for (const Block& item : b.children) {
        Element rowel = row().w(pct(100.0f)).items_start().gap(size * 0.35f);
        if (item.task >= 0) {
            rowel.child(task_cell(ctx, item));
        } else {
            Element marker = div().w(px(marker_width)).shrink(0.0f).pt(size * 0.1f)
                                 .text_align(TextAlign::End);
            std::string glyph;
            if (b.ordered) {
                glyph = std::to_string(number) + (b.marker == ')' ? ")" : ".");
            } else {
                glyph = kBullets[bullet_level % 3];
            }
            Element dot = text(glyph);
            dot.text_size(size).font_family(ctx.family).text_color(ctx.muted)
                .leading(ctx.line_height).text_selectable(false)
                .disable_cursor(Cursor::IBeam);
            marker.child(std::move(dot));
            if (ctx.props.parts.list_marker) ctx.props.parts.list_marker(marker);
            rowel.child(std::move(marker));
        }
        Element content = col().grow().gap(ctx.gap * 0.45f);
        for (const Block& child : item.children) content.child(block(ctx, child, depth + 1));
        rowel.child(std::move(content));
        list.child(std::move(rowel));
        if (b.ordered) ++number;
        if (ctx.props.parts.list_item) ctx.props.parts.list_item(rowel);
    }
    if (ctx.props.parts.list) ctx.props.parts.list(list);
    return list;
}

Element details_box(Ctx& ctx, const Block& b, int depth) {
    const std::string fold_key = ctx.block_state("fold", b);
    const int folded = ctx.fold(b, b.fold > 0 ? 0 : 1);
    Element box = col().w(pct(100.0f)).rounded(ctx.theme.radius_md)
                      .border(1.0f, ctx.border).bg(with_alpha(ctx.surface, 0.5f));
    Element head = row().w(pct(100.0f)).items_center().gap(ctx.size * 0.4f)
                       .px(ctx.size * 0.7f).py(ctx.size * 0.45f);
    Ui* ui = &ctx.ui;
    const int next = folded ? 0 : 1;
    Element chevron = text(folded ? "\u25B8" : "\u25BE");
    chevron.text_size(ctx.size).text_color(ctx.muted).text_selectable(false)
        .disable_cursor(Cursor::IBeam);
    head.child(std::move(chevron));
    std::vector<Inline> summary_inlines = b.inlines;
    if (summary_inlines.empty()) {
        Inline label_inline;
        label_inline.text = b.text.empty() ? label(ctx, "details") : b.text;
        summary_inlines.push_back(std::move(label_inline));
    }
    Element summary = paragraph_text(ctx, summary_inlines, ctx.size, FontWeight::SemiBold,
                                     ctx.heading, ctx.props.selectable);
    summary.grow();
    head.child(std::move(summary));
    head.cursor(Cursor::Hand).on_click([ui, fold_key, next]() {
        ui->state().set_int(fold_key, next);
        ui->request_repaint();
    });
    box.child(std::move(head));
    if (!folded) {
        Element content = col().w(pct(100.0f)).gap(ctx.gap * 0.5f)
                              .px(ctx.size * 0.7f).pb(ctx.size * 0.5f);
        for (const Block& child : b.children) content.child(block(ctx, child, depth + 1));
        box.child(std::move(content));
    }
    box.key(ctx.block_key(b));
    if (ctx.props.parts.details) ctx.props.parts.details(box);
    return box;
}

Element definition_block(Ctx& ctx, const Block& b, int depth) {
    Element box = col().w(pct(100.0f)).gap(ctx.size * 0.2f);
    Element term = paragraph_text(ctx, b.inlines, ctx.size, FontWeight::SemiBold, ctx.heading,
                                  ctx.props.selectable);
    box.child(std::move(term));
    Element defs = col().w(pct(100.0f)).pl(ctx.size * 1.2f).gap(ctx.size * 0.2f);
    for (const Block& child : b.children) defs.child(block(ctx, child, depth + 1));
    box.child(std::move(defs));
    box.key(ctx.block_key(b));
    if (ctx.props.parts.definition) ctx.props.parts.definition(box);
    return box;
}

Element properties_box(Ctx& ctx, const Document& doc) {
    Element box = col().w(pct(100.0f)).gap(ctx.size * 0.25f).rounded(ctx.theme.radius_md)
                      .border(1.0f, ctx.border).p(ctx.size * 0.6f);
    Element title_el = text(label(ctx, "properties"));
    title_el.text_size(ctx.size * 0.82f).font_family(ctx.family).font_weight(FontWeight::SemiBold)
        .text_color(ctx.muted).text_selectable(false).disable_cursor(Cursor::IBeam)
        .pb(ctx.size * 0.2f);
    box.child(std::move(title_el));
    for (const auto& [key, value] : doc.properties) {
        Element rowel = row().w(pct(100.0f)).items_start().gap(ctx.size * 0.5f);
        Element k = text(key);
        k.text_size(ctx.size * 0.9f).font_family(ctx.family).text_color(ctx.muted)
            .w(px(ctx.size * 7.0f)).shrink(0.0f).text_wrap(TextWrap::Ellipsis)
            .text_selectable(false).disable_cursor(Cursor::IBeam);
        if (ctx.props.parts.property_key) ctx.props.parts.property_key(k);
        rowel.child(std::move(k));
        Element v = text(value);
        v.text_size(ctx.size * 0.9f).font_family(ctx.family).text_color(ctx.text).grow()
            .text_selectable(ctx.props.selectable);
        if (!ctx.props.selectable) v.disable_cursor(Cursor::IBeam);
        if (ctx.props.properties_editable && ctx.props.on_property_change) {
            Ui* ui = &ctx.ui;
            const std::string prop_key = key;
            v.editable(true).key(ctx.key + "#prop:" + prop_key)
                .px(2.0f).rounded(4.0f).bg(with_alpha(ctx.theme.primary, 0.04f));
            auto cb = ctx.props.on_property_change;
            v.on_text_change([ui, cb, prop_key](const std::string& new_value) {
                if (cb) cb(prop_key, new_value);
                ui->request_repaint();
            });
        }
        if (ctx.props.parts.property_value) ctx.props.parts.property_value(v);
        rowel.child(std::move(v));
        box.child(std::move(rowel));
    }
    if (ctx.props.parts.properties) ctx.props.parts.properties(box);
    return box;
}

Element footnotes_section(Ctx& ctx, const Document& doc) {
    Element foot = col().w(pct(100.0f)).gap(ctx.gap * 0.5f).pt(ctx.gap);
    foot.child(div().w(pct(100.0f)).h(px(1.0f)).bg(ctx.border).my(ctx.size * 0.15f));
    Element heading = text(label(ctx, "footnotes"));
    heading.text_size(ctx.size * 0.9f).font_family(ctx.family).font_weight(FontWeight::SemiBold)
        .text_color(ctx.muted).text_selectable(false).disable_cursor(Cursor::IBeam);
    foot.child(std::move(heading));
    Ui* ui = &ctx.ui;
    const std::string key = ctx.key;
    for (const Footnote& fn : doc.footnotes) {
        Element rowel = row().w(pct(100.0f)).items_start().gap(ctx.size * 0.5f);
        Element mark = text("[" + std::to_string(fn.number) + "]");
        mark.text_size(ctx.size * 0.85f).font_family(ctx.family).text_color(ctx.link)
            .pt(ctx.size * 0.12f).cursor(Cursor::Hand).text_selectable(false)
            .disable_cursor(Cursor::IBeam).shrink(0.0f)
            .key(ctx.anchor_key("fn-" + fn.label));
        if (ctx.props.parts.footnote_ref) ctx.props.parts.footnote_ref(mark);
        rowel.child(std::move(mark));
        Element content = col().grow().gap(ctx.gap * 0.45f);
        for (const Block& b : fn.blocks) content.child(block(ctx, b, 0));
        if (ctx.props.show_footnote_backrefs) {
            Element back = text("\u21A9");
            back.text_size(ctx.size * 0.85f).font_family(ctx.family).text_color(ctx.muted)
                .text_selectable(false).disable_cursor(Cursor::IBeam).cursor(Cursor::Hand)
                .px(2.0f);
            const std::string target = "fnref-" + fn.label;
            back.on_click([ui, key, target]() {
                scroll_to_anchor(*ui, key, target, 8.0f);
            });
            content.child(std::move(back));
        }
        if (ctx.props.parts.footnote_item) ctx.props.parts.footnote_item(rowel);
        rowel.child(std::move(content));
        foot.child(std::move(rowel));
    }
    if (ctx.props.parts.footnotes) ctx.props.parts.footnotes(foot);
    return foot;
}

Element block(Ctx& ctx, const Block& b, int depth) {
    switch (b.kind) {
        case BlockKind::Paragraph: {
            if (b.inlines.empty()) return div();
            Element p;
            if (b.inlines.size() == 1 && b.inlines[0].kind == InlineKind::Image) {
                p = image_block(ctx, b.inlines[0]);
                if (ctx.props.streaming && &b == ctx.caret_at) {
                    p = wrap_block_caret(ctx, std::move(p), ctx.size);
                }
            } else if (b.inlines.size() == 1 && b.inlines[0].kind == InlineKind::Embed) {
                p = embed_block(ctx, b.inlines[0]);
                if (ctx.props.streaming && &b == ctx.caret_at) {
                    p = wrap_block_caret(ctx, std::move(p), ctx.size);
                }
            } else {
                p = paragraph_text(ctx, b.inlines, ctx.size, FontWeight::Regular, ctx.text, true,
                                   ctx.props.streaming && &b == ctx.caret_at);
                p = wrap_ref_anchors(ctx, std::move(p), b.inlines);
            }
            if (ctx.props.parts.paragraph) ctx.props.parts.paragraph(p);
            return p;
        }
        case BlockKind::Heading: {
            Element h = paragraph_text(ctx, b.inlines, heading_size(ctx, b.level),
                                       ctx.props.typography.heading_weight, ctx.heading, true,
                                       ctx.props.streaming && &b == ctx.caret_at,
                                       ctx.props.typography.heading_weight_num);
            h.pb(heading_bottom(ctx, b.level));
            const size_t i = size_t(std::clamp(b.level, 1, 6) - 1);
            if (ctx.props.parts.heading[i]) ctx.props.parts.heading[i](h);
            if (ctx.props.heading_permalinks) {
                Element row_el = row().w(pct(100.0f)).items_start().gap(ctx.size * 0.25f);
                h.grow();
                row_el.child(std::move(h));
                Element permalink = text("#");
                permalink.text_size(ctx.size * 0.8f).font_family(ctx.family)
                    .text_color(ctx.muted).text_selectable(false).disable_cursor(Cursor::IBeam)
                    .cursor(Cursor::Hand).pt(ctx.size * 0.15f);
                Ui* ui = &ctx.ui;
                const std::string clip = "#" + b.id;
                permalink.on_click([ui, clip]() {
                    ui->set_clipboard_text(clip);
                    ui->state().set_string("md#permalink", clip);
                    ui->request_repaint();
                });
                if (ctx.props.parts.heading_permalink) ctx.props.parts.heading_permalink(permalink);
                row_el.child(std::move(permalink));
                row_el.key(ctx.anchor_key(b.id));
                return row_el;
            }
            h.key(ctx.anchor_key(b.id));
            return h;
        }
        case BlockKind::ThematicBreak: {
            Element rule = div().w(pct(100.0f)).h(px(1.0f)).bg(ctx.border).my(ctx.size * 0.5f);
            if (ctx.props.parts.rule) ctx.props.parts.rule(rule);
            return rule;
        }
        case BlockKind::CodeBlock:
            return code_block(ctx, b);
        case BlockKind::MathBlock:
            return math_block(ctx, b);
        case BlockKind::Quote: {
            Element rowel = row().w(pct(100.0f)).items_stretch().gap(ctx.size * 0.7f);
            Element bar = div().w(px(3.0f)).rounded(1.5f).bg(ctx.quote_bar).shrink(0.0f);
            rowel.child(std::move(bar));
            Element content = col().grow().gap(ctx.gap * 0.5f);
            for (const Block& child : b.children) content.child(block(ctx, child, depth + 1));
            rowel.child(std::move(content));
            rowel.key(ctx.block_key(b));
            if (ctx.props.parts.quote) ctx.props.parts.quote(rowel);
            return rowel;
        }
        case BlockKind::Callout:
            return callout_box(ctx, b, depth);
        case BlockKind::Container:
            return container_box(ctx, b, depth);
        case BlockKind::Definition:
            return definition_block(ctx, b, depth);
        case BlockKind::Details:
            return details_box(ctx, b, depth);
        case BlockKind::List:
            return list_block(ctx, b, depth);
        case BlockKind::ListItem: {
            Element content = col().w(pct(100.0f)).gap(ctx.gap * 0.45f);
            for (const Block& child : b.children) content.child(block(ctx, child, depth + 1));
            return content;
        }
        case BlockKind::Table:
            return table(ctx, b);
        case BlockKind::Html: {
            Element box = div().w(pct(100.0f)).rounded(ctx.theme.radius_sm)
                              .bg(with_alpha(ctx.surface, 0.6f)).p(ctx.size * 0.6f);
            Element code = text(b.text);
            code.text_size(ctx.code_size * 0.92f).font_family(ctx.code_family)
                .text_color(ctx.muted).leading(1.45f).text_selectable(ctx.props.selectable);
            if (!ctx.props.selectable) code.disable_cursor(Cursor::IBeam);
            box.child(std::move(code));
            box.key(ctx.block_key(b));
            return box;
        }
        case BlockKind::Toc: {
            if (!ctx.document) return div();
            OutlineProps op;
            op.key = ctx.key;
            op.max_level = 3;
            op.labels = ctx.labels;
            op.parts = ctx.props.parts;
            Element toc = outline_view(ctx, *ctx.document, op);
            toc.key(ctx.block_key(b));
            if (ctx.props.parts.toc) ctx.props.parts.toc(toc);
            return toc;
        }
        case BlockKind::Frontmatter:
        case BlockKind::FootnoteDef:
            return div();
    }
    return div();
}

Element document(Ui& ui, const ViewProps& props) {
    const Theme& theme = ui.theme();
    const Typography& type = props.typography;
    Ctx ctx{ui, props, theme};
    ctx.size = type.size > 0.0f ? type.size : theme.font_size;
    ctx.line_height = type.line_height > 0.0f ? type.line_height : theme.line_height;
    ctx.gap = type.block_gap > 0.0f ? type.block_gap : ctx.size * 0.85f;
    ctx.family = type.font_family;
    ctx.code_family = type.code_family.empty() ? std::string("monospace") : type.code_family;
    ctx.code_size = ctx.size * (type.code_scale > 0.0f ? type.code_scale : 0.9f);
    ctx.text = or_color(type.text, theme.fg);
    ctx.muted = or_color(type.muted, theme.fg_muted);
    ctx.heading = or_color(type.heading, theme.fg);
    ctx.link = or_color(type.link, theme.primary);
    ctx.border = or_color(type.border, theme.border);
    ctx.code_bg = or_color(type.code_bg, theme.surface_alt);
    ctx.mark_bg = or_color(type.mark_bg, with_alpha(theme.primary, 0.22f));
    ctx.tag_bg = or_color(type.tag_bg, theme.surface_alt);
    ctx.quote_bar = or_color(type.quote_bar, theme.border);
    ctx.surface = theme.surface;
    ctx.search_bg = or_color(type.search_bg, with_alpha(theme.primary, 0.28f));
    ctx.table_header_bg = or_color(type.table_header_bg, ctx.code_bg);
    ctx.key = props.key.empty() ? std::string("md") : props.key;
    ctx.source = props.source;
    ctx.labels = props.labels;
    for (const MarkdownExtension& ext : props.extensions) {
        if (!ctx.labels.translate && ext.labels.translate) ctx.labels.translate = ext.labels.translate;
    }
    if (props.search_highlight && !props.search_query.empty()) {
        ctx.search_enabled = true;
        ctx.search_query_lower = detail::unicode_casefold(props.search_query);
        if (ctx.search_query_lower.empty()) ctx.search_query_lower = props.search_query;
    }

    const bool can_edit = (props.editing || props.live_preview) &&
                          static_cast<bool>(props.on_edit) && !props.source.empty();
    std::shared_ptr<const Document> document;
    if (props.document && !can_edit) {
        document = props.document;
    } else if (props.streaming) {
        const std::string repaired = repair_stream(ctx.source);
        if (props.extensions.empty()) {
            document = parse_cached(repaired, props.options);
        } else {
            document = std::make_shared<Document>(parse(repaired, props.options, props.extensions));
        }
    } else if (!props.extensions.empty()) {
        document = std::make_shared<Document>(parse(ctx.source, props.options, props.extensions));
    } else {
        document = parse_cached(ctx.source, props.options);
    }
    ctx.document = document.get();
    collect_block_titles(document->blocks, ctx.link_titles);

    if (props.streaming && !document->blocks.empty()) {
        const Block& last = document->blocks.back();
        if (last.kind == BlockKind::Paragraph || last.kind == BlockKind::Heading) {
            ctx.caret_at = &last;
        } else {
            // Find the last inline-bearing block inside containers; when the
            // final block has no text (code/table/math/image/html), attach the
            // streaming overlay to that block itself.
            std::function<void(const Block&)> find_last = [&](const Block& b) {
                if (b.kind == BlockKind::Paragraph || b.kind == BlockKind::Heading) {
                    ctx.caret_at = &b;
                }
                for (const Block& child : b.children) find_last(child);
            };
            find_last(last);
            if (!ctx.caret_at) ctx.caret_block = &last;
        }
    }

    Element root = col().w(pct(100.0f)).gap(ctx.gap);
    const int editing_at = can_edit ? ui.state().get_int(ctx.key + "#editing", -1) : -1;
    if (can_edit) {
        const std::string& hint_text = editing_at >= 0 ? props.edit_hint_active : props.edit_hint;
        if (!hint_text.empty()) {
            Element hint = text(hint_text);
            hint.text_size(ctx.size * 0.78f).font_family(ctx.family).text_color(ctx.muted)
                .text_selectable(false).disable_cursor(Cursor::IBeam).pb(ctx.size * 0.15f);
            root.child(std::move(hint));
        }
    }
    auto block_for = [&](const Block& source_block) -> Element {
        if (source_block.kind == BlockKind::Frontmatter) {
            if (props.show_properties && !document->properties.empty()) {
                return properties_box(ctx, *document);
            }
            return div();
        }
        return block(ctx, source_block, 0);
    };

    const bool virtual_mode = props.virtualize && props.scroll && !can_edit &&
                              props.virtual_height > 0.0f && props.virtual_width > 0.0f &&
                              !ctx.source.empty() && !document->blocks.empty();
    if (virtual_mode) {
        const uint64_t hash =
            virtual_hash(ctx.source) ^ (virtual_style_hash(ctx) * 0x9E3779B97F4A7C15ull);
        const size_t n = document->blocks.size();
        const std::string prefix = ctx.key + "#block:";
        Element content = col().w(pct(100.0f)).gap(0.0f);
        std::vector<float> heights;
        if (!virtual_heights(ctx, hash, props.virtual_width, n, heights)) {
            for (size_t i = 0; i < n; ++i) {
                Element wrapper = div().w(pct(100.0f)).pb(ctx.gap).key(prefix + std::to_string(i));
                Element el = block_for(document->blocks[i]);
                if (&document->blocks[i] == ctx.caret_block) {
                    el = wrap_block_caret(ctx, std::move(el), ctx.size);
                }
                wrapper.child(std::move(el));
                content.child(std::move(wrapper));
            }
            schedule_virtual_measure(ui, ctx.key, prefix, ctx.key + "#scroll", hash,
                                     props.virtual_width, n);
        } else {
            std::vector<float> offsets(n, 0.0f);
            float total = 0.0f;
            for (size_t i = 0; i < n; ++i) {
                offsets[i] = total;
                total += heights[i];
            }
            const float scroll = ui.scroll_offset(ctx.key + "#scroll");
            const float overscan = props.virtual_overscan > 0.0f ? props.virtual_overscan : 400.0f;
            size_t first = 0;
            while (first + 1 < n && offsets[first] + heights[first] < scroll - overscan) ++first;
            size_t last_index = n;
            for (size_t i = first; i < n; ++i) {
                if (offsets[i] > scroll + props.virtual_height + overscan) {
                    last_index = i;
                    break;
                }
            }
            if (last_index <= first) last_index = std::min(n, first + 1);
            if (first > 0) content.child(div().w(pct(100.0f)).h(px(offsets[first])));
            for (size_t i = first; i < last_index; ++i) {
                Element wrapper = div().w(pct(100.0f)).pb(ctx.gap).key(prefix + std::to_string(i));
                wrapper.child(block_for(document->blocks[i]));
                content.child(std::move(wrapper));
            }
            const float end = offsets[last_index - 1] + heights[last_index - 1];
            if (end < total) content.child(div().w(pct(100.0f)).h(px(total - end)));
            schedule_virtual_measure(ui, ctx.key, prefix, ctx.key + "#scroll", hash,
                                     props.virtual_width, n);
            root.virtualized(true);
            root.virtual_row_height(std::max(1.0f, total / float(n)));
            root.virtual_overscan_rows(3.0f);

            std::vector<uint32_t> begins(n, 0);
            for (size_t i = 0; i < n; ++i) begins[i] = document->blocks[i].range.begin;
            std::map<std::string, float, std::less<>> anchors;
            for (const Heading& heading : document->headings()) {
                const auto it = std::upper_bound(begins.begin(), begins.end(), heading.range.begin);
                if (it == begins.begin()) continue;
                const size_t index = size_t((it - begins.begin()) - 1);
                if (index < offsets.size()) anchors[heading.id] = offsets[index];
            }
            virtual_register_anchors(ctx.key, std::move(anchors));
        }
        root.child(std::move(content));
    } else {
        virtual_register_anchors(ctx.key, {});
        const size_t block_count = document->blocks.size();
        for (size_t bi = 0; bi < block_count; ++bi) {
            const Block& b = document->blocks[bi];
            if (b.kind == BlockKind::Frontmatter) {
                if (props.show_properties && !document->properties.empty()) {
                    root.child(properties_box(ctx, *document));
                }
                continue;
            }
            if (can_edit && editing_at == int(b.range.begin)) {
                root.child(block_editor(ctx, b));
                continue;
            }
            Element el = block(ctx, b, 0);
            if (!b.block_id.empty()) {
                Element anchor = col().w(pct(100.0f)).gap(0.0f)
                                     .key(ctx.anchor_key("^" + b.block_id));
                anchor.child(std::move(el));
                el = std::move(anchor);
            }
            if (&b == ctx.caret_block) el = wrap_block_caret(ctx, std::move(el), ctx.size);
            if (can_edit) {
                Ui* ui_ptr = &ui;
                const std::string sk = ctx.key;
                const int begin = int(b.range.begin);
                const int end = int(b.range.end);
                el.cursor(Cursor::IBeam).on_click([ui_ptr, sk, begin, end]() {
                    const int session = ui_ptr->state().get_int(sk + "#edit_session", 0) + 1;
                    ui_ptr->state().set_int(sk + "#edit_session", session);
                    ui_ptr->state().set_int(sk + "#editing", begin);
                    ui_ptr->state().set_int(sk + "#edit_begin", begin);
                    ui_ptr->state().set_int(sk + "#edit_end", end);
                    ui_ptr->focus_edit(sk + "#edit:" + std::to_string(session));
                    ui_ptr->request_repaint();
                });
            }
            root.child(std::move(el));
        }
    }

    if (props.footnotes_section && !document->footnotes.empty()) {
        root.child(footnotes_section(ctx, *document));
    }
    if (props.parts.document) props.parts.document(root);
    if (type.max_width > 0.0f) {
        root.max_w(px(type.max_width));
        root.margin_auto_x();
    }

    Ui* ui_ptr = &ui;
    const std::string key = ctx.key;
    const auto user = props.on_link;
    const auto titles = ctx.link_titles;
    const SecurityOptions security = props.security;
    root.on_link([user, ui_ptr, key, titles, security](std::string_view href) -> bool {
        LinkEvent event;
        const bool wiki = href.substr(0, 5) == "wiki:";
        const bool tag = href.substr(0, 4) == "tag:";
        const bool footnote = href.substr(0, 9) == "footnote:";
        if (wiki || tag || footnote) {
            const size_t colon = href.find(':');
            const std::string_view rest = href.substr(colon + 1);
            if (wiki) {
                event.kind = LinkKind::Wiki;
                event.target = std::string(rest.substr(0, rest.find('#')));
                const size_t hash = rest.find('#');
                if (hash != std::string_view::npos) {
                    event.fragment = std::string(rest.substr(hash + 1));
                }
            } else if (tag) {
                event.kind = LinkKind::Tag;
                event.target = std::string(rest);
            } else {
                event.kind = LinkKind::Footnote;
                event.target = std::string(rest);
            }
            event.href = std::string(rest);
            event.safe = true;
        } else if (!href.empty() && href.front() == '#') {
            event.kind = LinkKind::Anchor;
            event.href = std::string(href);
            event.target = std::string(href.substr(1));
            event.safe = true;
        } else {
            event.kind = LinkKind::External;
            event.href = std::string(href);
            event.target = event.href;
            event.safe = is_safe_url(event.href, security);
        }
        const auto title_it = titles.find(std::string(href));
        if (title_it != titles.end()) event.title = title_it->second;
        if (user && user(event)) return true;
        if (event.kind == LinkKind::Anchor) {
            std::string target = event.target;
            if (!target.empty() && target.front() == '#') target.erase(0, 1);
            if (target.empty()) return false;
            return scroll_to_anchor(*ui_ptr, key, target, 8.0f);
        }
        if (event.kind == LinkKind::Footnote) {
            return scroll_to_anchor(*ui_ptr, key, "fn-" + event.target, 8.0f);
        }
        if (event.kind == LinkKind::Wiki || event.kind == LinkKind::Tag) return true;
        if (!event.safe) return true; // consume rejected schemes instead of opening them
        return false;
    });

    if (props.scroll) {
        root.h(pct(100.0f)).scroll_enabled(true).scroll_key(key + "#scroll");
        ScrollOptions options;
        options.enabled = true;
        options.mode = ScrollbarMode::Auto;
        root.scroll_options(options);
    }
    return root;
}

Element outline_view(Ctx& ctx, const Document& doc, const OutlineProps& props) {
    return bamboo::markdown::outline(ctx.ui, doc, props);
}

} // namespace bamboo::markdown::ui

namespace bamboo::markdown {

bool scroll_to_anchor(Ui& ui, std::string_view key, std::string_view id, float margin) {
    if (ui.scroll_into_view(std::string(key) + "#" + std::string(id), margin)) return true;
    float offset = 0.0f;
    if (ui::virtual_lookup_anchor(std::string(key), id, offset)) {
        ui.set_scroll_offset(std::string(key) + "#scroll", std::max(0.0f, offset - margin));
        ui.request_repaint();
        return true;
    }
    return false;
}

Element outline(Ui& ui, const Document& doc, std::string_view key, int max_level) {
    OutlineProps props;
    props.key = std::string(key);
    props.max_level = max_level;
    return outline(ui, doc, props);
}

Element outline(Ui& ui, const Document& doc, const OutlineProps& props) {
    const Theme& theme = ui.theme();
    Element col_el = col().w(pct(100.0f)).gap(1.0f);
    std::string active_id = props.active_id;
    const std::string key = props.key.empty() ? std::string("md") : props.key;
    if (active_id.empty() && props.show_active) {
        float offset = 0.0f;
        std::string derived;
        if (ui::virtual_anchor_list(key, "", ui.scroll_offset(key + "#scroll"), offset, derived)) {
            active_id = derived;
        }
    }
    for (const Heading& h : doc.headings()) {
        if (h.level > props.max_level) continue;
        const bool active = props.show_active && !active_id.empty() && active_id == h.id;
        Element row_el = row().w(pct(100.0f)).items_center().gap(6.0f)
                             .pl(float(h.level - 1) * 14.0f).rounded(6.0f)
                             .px(6.0f).py(3.0f);
        if (active) row_el.bg(with_alpha(theme.primary, 0.12f));
        Element label_el = text(h.text);
        label_el.text_size(theme.font_size * (h.level == 1 ? 0.95f : 0.88f))
            .font_weight(h.level <= 2 ? FontWeight::SemiBold : FontWeight::Regular)
            .text_color(active ? theme.primary : (h.level <= 2 ? theme.fg : theme.fg_muted))
            .text_wrap(TextWrap::Ellipsis).grow().text_selectable(false)
            .disable_cursor(Cursor::IBeam);
        row_el.child(std::move(label_el));
        Ui* ui_ptr = &ui;
        const std::string k = key;
        const std::string id = h.id;
        row_el.cursor(Cursor::Hand).on_click([ui_ptr, k, id]() {
            scroll_to_anchor(*ui_ptr, k, id, 12.0f);
        });
        col_el.child(std::move(row_el));
    }
    if (props.parts.toc) props.parts.toc(col_el);
    if (props.parts.document) props.parts.document(col_el);
    return col_el;
}

} // namespace bamboo::markdown

namespace bamboo::markdown::ui {
Element outline(Ui& ui, const Document& doc, std::string_view key, int max_level) {
    return markdown::outline(ui, doc, key, max_level);
}
Element outline(Ui& ui, const Document& doc, const OutlineProps& props) {
    return markdown::outline(ui, doc, props);
}
} // namespace bamboo::markdown::ui
