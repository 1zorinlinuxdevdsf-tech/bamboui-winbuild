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

// The reading renderer: one builder per block kind, built from the same
// primitives any app uses (text nodes with runs, divs, grid). Chrome (markers,
// checkboxes, copy buttons) is not selectable and shows a hand, so a drag
// across a document copies prose and never bullet glyphs.

#include "MarkdownUi.hpp"

#include <bamboo/ui/cursor.hpp>

#include <algorithm>
#include <cmath>

namespace bamboo::markdown::ui {

namespace {

Color or_color(Color value, Color fallback) { return value.visible() ? value : fallback; }

float heading_size(const Ctx& ctx, int level) {
    const int i = std::clamp(level, 1, 6) - 1;
    return ctx.size * ctx.props.typography.heading_scale[size_t(i)];
}

void click_state(Ui& ui, std::string key, int value) {
    ui.state().set_int(key, value);
    ui.request_repaint();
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

Element task_cell(Ctx& ctx, const Block& b) {
    const size_t at = b.task_offset;
    const std::string key = ctx.state_key("task", at);
    const bool done = ctx.task_state(at, b.task == 1);
    Element cell = div().w(px(22.0f)).pt(ctx.size * 0.2f).shrink(0.0f).items_start();
    Element box = check_glyph(ctx, done);
    Ui* ui = &ctx.ui;
    TaskEvent event;
    event.checked = !done;
    event.offset = uint32_t(at);
    event.text = plain_text(b.inlines);
    auto handler = ctx.props.on_task_toggle;
    box.cursor(Cursor::Hand).on_click([ui, key, done, handler, event]() {
        ui->state().set_int(key, done ? 0 : 1);
        if (handler) handler(event);
        ui->request_repaint();
    });
    cell.child(std::move(box));
    return cell;
}

// Margin under a block: blocks are spaced by the document gap, headings need
// a little more air above the following paragraph.
float heading_bottom(const Ctx& ctx, int level) { return level <= 2 ? ctx.size * 0.35f : ctx.size * 0.2f; }

} // namespace

Element paragraph_text(Ctx& ctx, const std::vector<Inline>& inlines, float size, FontWeight weight,
                       Color color, bool selectable, bool caret, float weight_num) {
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

    // Streaming indicator: painted as an absolute overlay after the final
    // wrapped line, never as a text run. The glyph/character used to join the
    // paragraph string, so showing/hiding it changed wrapping and bubble
    // height and could leak into selection/copy.
    if (!caret || !ctx.props.streaming) return el;
    const StreamingCaretMode mode = ctx.props.streaming_caret;
    if (mode == StreamingCaretMode::None) return el;
    if (mode == StreamingCaretMode::Svg && ctx.props.streaming_svg.empty()) return el;

    Element wrap = col().w(pct(100.0f));
    wrap.child(el);

    const Color caret_color = ctx.props.streaming_color.visible()
                                  ? ctx.props.streaming_color
                                  : ctx.theme.primary;
    Element indicator;
    if (mode == StreamingCaretMode::Svg) {
        float h = ctx.props.streaming_svg_height > 0.0f
                      ? ctx.props.streaming_svg_height
                      : (ctx.props.streaming_svg_width > 0.0f
                             ? ctx.props.streaming_svg_width
                             : size * 1.2f);
        float w = ctx.props.streaming_svg_width > 0.0f
                      ? ctx.props.streaming_svg_width
                      : h;
        indicator = div().size(px(w), px(h)).absolute().left(0.0f).top(0.0f)
                        .ignore_pointer().icon_svg(ctx.props.streaming_svg)
                        .icon_tint(caret_color);
    } else {
        indicator = text("\u258D");
        indicator.text_size(size).font_family(ctx.family).text_color(caret_color)
            .leading(ctx.line_height).text_wrap(TextWrap::NoWrap)
            .text_selectable(false).disable_cursor(Cursor::IBeam)
            .ignore_pointer().absolute().left(0.0f).top(0.0f);
    }
    wrap.child(indicator);

    const NodeId text_id = el.id();
    const NodeId caret_id = indicator.id();
    const float gap = mode == StreamingCaretMode::Svg ? 3.0f : 1.0f;
    wrap.on_layout([text_id, caret_id, gap](Rect wrap_rect) {
        Frame& frame = detail::frame();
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

Element list_block(Ctx& ctx, const Block& b) {
    Element list = col().w(pct(100.0f)).gap(b.tight ? ctx.size * 0.18f : ctx.size * 0.45f);
    const float size = ctx.size;
    size_t number = size_t(std::max(1, b.start));
    for (const Block& item : b.children) {
        Element rowel = row().w(pct(100.0f)).items_start().gap(size * 0.35f);
        if (item.task >= 0) {
            rowel.child(task_cell(ctx, item));
        } else {
            Element marker = div().w(px(size * 1.1f)).shrink(0.0f).pt(size * 0.1f)
                                 .text_align(TextAlign::End);
            Element dot = text(b.ordered ? std::to_string(number) + "." : "\u2022");
            dot.text_size(size).font_family(ctx.family).text_color(ctx.muted)
                .leading(ctx.line_height).text_selectable(false)
                .disable_cursor(Cursor::IBeam);
            marker.child(std::move(dot));
            if (ctx.props.parts.list_marker) ctx.props.parts.list_marker(marker);
            rowel.child(std::move(marker));
        }
        Element content = col().grow().gap(ctx.gap * 0.45f);
        for (const Block& child : item.children) content.child(block(ctx, child));
        rowel.child(std::move(content));
        list.child(std::move(rowel));
        if (b.ordered) ++number;
        if (ctx.props.parts.list_item) ctx.props.parts.list_item(rowel);
    }
    if (ctx.props.parts.list) ctx.props.parts.list(list);
    return list;
}

Element callout_box(Ctx& ctx, const Block& b) {
    const Color accent = callout_color(b.info, ctx.theme);
    const std::vector<Inline> title_inlines = [&] {
        if (!b.inlines.empty()) return b.inlines;
        Inline t;
        t.text = default_callout_title(b.info);
        return std::vector<Inline>{t};
    }();
    const size_t at = b.range.begin;
    const int fold_default = b.fold < 0 ? 1 : 0;
    const int folded = ctx.fold(at, fold_default);
    const std::string fold_key = ctx.state_key("fold", at);

    // The icon is optional: callout_icons hides every callout icon, and
    // resolve_callout_icon can return a custom SVG, a glyph, or "" per type.
    std::string icon_source;
    if (ctx.props.callout_icons) {
        icon_source = ctx.props.resolve_callout_icon
                          ? ctx.props.resolve_callout_icon(b.info)
                          : callout_icon(b.info);
    }
    const size_t icon_at = icon_source.find_first_not_of(" \t\r\n");
    const bool has_icon = icon_at != std::string::npos;
    const float icon_side = ctx.size * 1.25f;
    const float icon_gap = ctx.size * 0.4f;

    Element box = col().w(pct(100.0f)).rounded(ctx.theme.radius_md)
                      .bg(with_alpha(accent, 0.10f))
                      .border(1.0f, with_alpha(accent, 0.30f)).pl(3.0f);
    Element body = col().w(pct(100.0f)).pl(ctx.size * 0.75f).pr(ctx.size * 0.8f)
                       .py(ctx.size * 0.5f).gap(ctx.size * 0.35f);
    Element head = row().w(pct(100.0f)).items_center().gap(icon_gap);
    if (has_icon) {
        // Square, flex-centered icon box: glyph baselines vary wildly between
        // fonts, while the SVG path is optically centered at every size.
        Element icon = row().items_center().justify_center()
                           .size(px(icon_side), px(icon_side)).shrink(0.0f);
        if (icon_source[icon_at] == '<') {
            const float glyph_side = ctx.size * 1.12f;
            Element glyph = div().size(px(glyph_side), px(glyph_side))
                                .icon_svg(icon_source.substr(icon_at))
                                .icon_tint(accent);
            icon.child(std::move(glyph));
        } else {
            Element glyph = text(icon_source.substr(icon_at));
            glyph.text_size(ctx.size * 0.95f).text_color(accent).leading(1.0f)
                .text_align(TextAlign::Center).text_selectable(false)
                .disable_cursor(Cursor::IBeam).shrink(0.0f);
            icon.child(std::move(glyph));
        }
        if (ctx.props.parts.callout_icon) ctx.props.parts.callout_icon(icon);
        head.child(std::move(icon));
    }
    Element title = paragraph_text(ctx, title_inlines, ctx.size, FontWeight::SemiBold, accent);
    title.grow();
    if (ctx.props.parts.callout_title) ctx.props.parts.callout_title(title);
    head.child(std::move(title));
    if (b.fold != 0) {
        Ui* ui = &ctx.ui;
        const int next = folded ? 0 : 1;
        Element chevron = text(folded ? "\u25BE" : "\u25B8");
        chevron.text_size(ctx.size).text_color(accent).text_selectable(false)
            .disable_cursor(Cursor::IBeam).cursor(Cursor::Hand).px(4.0f)
            .on_click([ui, fold_key, next]() { click_state(*ui, fold_key, next); });
        head.child(std::move(chevron));
    }
    if (ctx.props.parts.callout_head) ctx.props.parts.callout_head(head);
    body.child(std::move(head));
    if (!folded) {
        Element content = col().w(pct(100.0f)).gap(ctx.gap * 0.5f);
        if (has_icon) content.pl(icon_side + icon_gap);
        for (const Block& child : b.children) content.child(block(ctx, child));
        body.child(std::move(content));
    }
    box.child(std::move(body));
    if (ctx.props.parts.callout) ctx.props.parts.callout(box);
    const auto by_type = ctx.props.parts.callout_type.find(b.info);
    if (by_type != ctx.props.parts.callout_type.end() && by_type->second) by_type->second(box);
    return box;
}

Element details_box(Ctx& ctx, const Block& b) {
    const size_t at = b.range.begin;
    const std::string fold_key = ctx.state_key("fold", at);
    const int folded = ctx.fold(at, b.fold > 0 ? 0 : 1);
    Element box = col().w(pct(100.0f)).rounded(ctx.theme.radius_md)
                      .border(1.0f, ctx.border).bg(with_alpha(ctx.surface, 0.5f));
    Element head = row().w(pct(100.0f)).items_center().gap(ctx.size * 0.4f)
                       .px(ctx.size * 0.7f).py(ctx.size * 0.45f);
    Ui* ui = &ctx.ui;
    const int next = folded ? 0 : 1;
    Element chevron = text(folded ? "\u25B8" : "\u25BE");
    chevron.text_size(ctx.size).text_color(ctx.muted).text_selectable(false)
        .disable_cursor(Cursor::IBeam).cursor(Cursor::Hand)
        .on_click([ui, fold_key, next]() { click_state(*ui, fold_key, next); });
    head.child(std::move(chevron));
    Element summary = paragraph_text(ctx, b.inlines, ctx.size, FontWeight::SemiBold, ctx.heading);
    summary.grow();
    head.child(std::move(summary));
    box.child(std::move(head));
    if (!folded) {
        Element content = col().w(pct(100.0f)).gap(ctx.gap * 0.5f)
                              .px(ctx.size * 0.7f).pb(ctx.size * 0.5f);
        for (const Block& child : b.children) content.child(block(ctx, child));
        box.child(std::move(content));
    }
    return box;
}

Element properties_box(Ctx& ctx, const Document& doc) {
    Element box = col().w(pct(100.0f)).gap(ctx.size * 0.25f).rounded(ctx.theme.radius_md)
                      .border(1.0f, ctx.border).p(ctx.size * 0.6f);
    Element label = text("Properties");
    label.text_size(ctx.size * 0.82f).font_family(ctx.family).font_weight(FontWeight::SemiBold)
        .text_color(ctx.muted).text_selectable(false).disable_cursor(Cursor::IBeam)
        .pb(ctx.size * 0.2f);
    box.child(std::move(label));
    for (const auto& [key, value] : doc.properties) {
        Element rowel = row().w(pct(100.0f)).items_start().gap(ctx.size * 0.5f);
        Element k = text(key);
        k.text_size(ctx.size * 0.9f).font_family(ctx.family).text_color(ctx.muted)
            .w(px(ctx.size * 7.0f)).shrink(0.0f).text_wrap(TextWrap::Ellipsis)
            .text_selectable(false).disable_cursor(Cursor::IBeam);
        rowel.child(std::move(k));
        Element v = text(value);
        v.text_size(ctx.size * 0.9f).font_family(ctx.family).text_color(ctx.text).grow();
        rowel.child(std::move(v));
        box.child(std::move(rowel));
    }
    if (ctx.props.parts.properties) ctx.props.parts.properties(box);
    return box;
}

Element block(Ctx& ctx, const Block& b) {
    switch (b.kind) {
        case BlockKind::Paragraph: {
            if (b.inlines.empty()) return div();
            Element p;
            if (b.inlines.size() == 1 && b.inlines[0].kind == InlineKind::Image) {
                p = image_block(ctx, b.inlines[0]);
            } else if (b.inlines.size() == 1 && b.inlines[0].kind == InlineKind::Embed) {
                p = embed_block(ctx, b.inlines[0]);
            } else {
                p = paragraph_text(ctx, b.inlines, ctx.size, FontWeight::Regular, ctx.text, true,
                                   ctx.props.streaming && &b == ctx.caret_at);
            }
            if (ctx.props.parts.paragraph) ctx.props.parts.paragraph(p);
            return p;
        }
        case BlockKind::Heading: {
            Element h = paragraph_text(ctx, b.inlines, heading_size(ctx, b.level),
                                       ctx.props.typography.heading_weight, ctx.heading, true,
                                       ctx.props.streaming && &b == ctx.caret_at,
                                       ctx.props.typography.heading_weight_num);
            h.key(ctx.anchor_key(b.id));
            h.pb(heading_bottom(ctx, b.level));
            const size_t i = size_t(std::clamp(b.level, 1, 6) - 1);
            if (ctx.props.parts.heading[i]) ctx.props.parts.heading[i](h);
            return h;
        }
        case BlockKind::ThematicBreak: {
            Element rule = div().w(pct(100.0f)).h(px(1.0f)).bg(ctx.border).my(ctx.size * 0.5f);
            if (ctx.props.parts.rule) ctx.props.parts.rule(rule);
            return rule;
        }
        case BlockKind::CodeBlock:
            return code_block(ctx, b);
        case BlockKind::MathBlock: {
            Element box = col().w(pct(100.0f)).items_center().py(ctx.size * 0.35f);
            Element m = text(tex_to_unicode(b.text));
            m.text_size(ctx.size * 1.12f).font_family(ctx.family).text_color(ctx.heading)
                .leading(ctx.line_height).text_align(TextAlign::Center);
            box.child(std::move(m));
            if (ctx.props.parts.math_block) ctx.props.parts.math_block(box);
            return box;
        }
        case BlockKind::Quote: {
            Element rowel = row().w(pct(100.0f)).items_stretch().gap(ctx.size * 0.7f);
            Element bar = div().w(px(3.0f)).rounded(1.5f).bg(ctx.quote_bar).shrink(0.0f);
            rowel.child(std::move(bar));
            Element content = col().grow().gap(ctx.gap * 0.5f);
            for (const Block& child : b.children) content.child(block(ctx, child));
            rowel.child(std::move(content));
            if (ctx.props.parts.quote) ctx.props.parts.quote(rowel);
            return rowel;
        }
        case BlockKind::Callout:
            return callout_box(ctx, b);
        case BlockKind::Details:
            return details_box(ctx, b);
        case BlockKind::List:
            return list_block(ctx, b);
        case BlockKind::ListItem: {
            Element content = col().w(pct(100.0f)).gap(ctx.gap * 0.45f);
            for (const Block& child : b.children) content.child(block(ctx, child));
            return content;
        }
        case BlockKind::Table:
            return table(ctx, b);
        case BlockKind::Html: {
            Element box = div().w(pct(100.0f)).rounded(ctx.theme.radius_sm)
                              .bg(with_alpha(ctx.surface, 0.6f)).p(ctx.size * 0.6f);
            Element code = text(b.text);
            code.text_size(ctx.code_size * 0.92f).font_family(ctx.code_family)
                .text_color(ctx.muted).leading(1.45f);
            box.child(std::move(code));
            return box;
        }
        case BlockKind::Frontmatter:
            return div();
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
    ctx.key = props.key.empty() ? std::string("md") : props.key;
    ctx.source = props.source;

    std::shared_ptr<const Document> document;
    if (props.document) {
        document = props.document;
    } else if (props.streaming) {
        // Streaming a raw source closes marks that are still open at the end
        // ("**bold" renders bold while its closing "**" is in flight).
        const std::string repaired = repair_stream(ctx.source);
        document = parse_cached(repaired, props.options);
    } else {
        document = parse_cached(ctx.source, props.options);
    }

    if (props.streaming) {
        std::function<void(const std::vector<Block>&)> find_last = [&](const std::vector<Block>& list) {
            for (const Block& b : list) {
                if (b.kind == BlockKind::Paragraph || b.kind == BlockKind::Heading) {
                    ctx.caret_at = &b;
                }
                find_last(b.children);
            }
        };
        find_last(document->blocks);
    }

    Element root = col().w(pct(100.0f)).gap(ctx.gap);
    const bool can_edit = props.editing && static_cast<bool>(props.on_edit);
    const int editing_at = can_edit ? ui.state().get_int(ctx.key + "#editing", -1) : -1;
    if (can_edit) {
        const std::string& hint_text =
            editing_at >= 0 ? props.edit_hint_active : props.edit_hint;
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
        return block(ctx, source_block);
    };

    // Virtualization is opt-in and off while editing: the first frame builds
    // every block to measure real heights, then only the window is mounted.
    const bool virtual_mode = props.virtualize && props.scroll && !props.editing &&
                              props.virtual_height > 0.0f && props.virtual_width > 0.0f &&
                              !ctx.source.empty() && !document->blocks.empty();
    auto anchors = std::make_shared<std::map<std::string, float, std::less<>>>();
    if (virtual_mode) {
        const uint64_t hash =
            virtual_hash(ctx.source) ^ (virtual_style_hash(ctx) * 0x9E3779B97F4A7C15ull);
        const size_t n = document->blocks.size();
        const std::string prefix = ctx.key + "#block:";
        Element content = col().w(pct(100.0f)).gap(0.0f);
        std::vector<float> heights;
        if (!virtual_heights(ctx.key, hash, props.virtual_width, n, heights)) {
            for (size_t i = 0; i < n; ++i) {
                Element wrapper = div().w(pct(100.0f)).pb(ctx.gap).key(prefix + std::to_string(i));
                wrapper.child(block_for(document->blocks[i]));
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
            const float overscan =
                props.virtual_overscan > 0.0f ? props.virtual_overscan : 400.0f;
            size_t first = 0;
            while (first + 1 < n && offsets[first] + heights[first] < scroll - overscan) ++first;
            size_t last = n;
            for (size_t i = first; i < n; ++i) {
                if (offsets[i] > scroll + props.virtual_height + overscan) {
                    last = i;
                    break;
                }
            }
            if (last <= first) last = std::min(n, first + 1);
            if (first > 0) content.child(div().w(pct(100.0f)).h(px(offsets[first])));
            for (size_t i = first; i < last; ++i) {
                Element wrapper = div().w(pct(100.0f)).pb(ctx.gap).key(prefix + std::to_string(i));
                wrapper.child(block_for(document->blocks[i]));
                content.child(std::move(wrapper));
            }
            const float end = offsets[last - 1] + heights[last - 1];
            if (end < total) content.child(div().w(pct(100.0f)).h(px(total - end)));
            root.virtualized(true);
            root.virtual_row_height(std::max(1.0f, total / float(n)));
            root.virtual_overscan_rows(3.0f);

            // An anchor to an unmounted heading resolves through the cache.
            std::vector<uint32_t> begins(n, 0);
            for (size_t i = 0; i < n; ++i) begins[i] = document->blocks[i].range.begin;
            for (const Heading& heading : document->headings()) {
                const auto it = std::upper_bound(begins.begin(), begins.end(), heading.range.begin);
                if (it == begins.begin()) continue;
                const size_t index = size_t((it - begins.begin()) - 1);
                if (index < offsets.size()) (*anchors)[heading.id] = offsets[index];
            }
        }
        root.child(std::move(content));
    } else {
        for (const Block& b : document->blocks) {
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
            Element el = block(ctx, b);
            if (can_edit) {
                Ui* ui_ptr = &ui;
                const std::string sk = ctx.key;
                const int begin = int(b.range.begin);
                const int end = int(b.range.end);
                const std::string ek = sk + "#edit:" + std::to_string(begin);
                el.cursor(Cursor::IBeam).on_click([ui_ptr, sk, begin, end, ek]() {
                    ui_ptr->state().set_int(sk + "#editing", begin);
                    ui_ptr->state().set_int(sk + "#edit_begin", begin);
                    ui_ptr->state().set_int(sk + "#edit_end", end);
                    ui_ptr->focus_edit(ek);
                    ui_ptr->request_repaint();
                });
            }
            root.child(std::move(el));
        }
    }

    if (props.footnotes_section && !document->footnotes.empty()) {
        Element foot = col().w(pct(100.0f)).gap(ctx.gap * 0.5f).pt(ctx.gap);
        foot.child(div().w(pct(100.0f)).h(px(1.0f)).bg(ctx.border).my(ctx.size * 0.15f));
        Element label = text("Footnotes");
        label.text_size(ctx.size * 0.9f).font_family(ctx.family).font_weight(FontWeight::SemiBold)
            .text_color(ctx.muted).text_selectable(false).disable_cursor(Cursor::IBeam);
        foot.child(std::move(label));
        for (const Footnote& fn : document->footnotes) {
            Element rowel = row().w(pct(100.0f)).items_start().gap(ctx.size * 0.5f);
            Element mark = text("[" + std::to_string(fn.number) + "]");
            mark.text_size(ctx.size * 0.85f).font_family(ctx.family).text_color(ctx.link)
                .pt(ctx.size * 0.12f).cursor(Cursor::Hand).text_selectable(false)
                .disable_cursor(Cursor::IBeam).shrink(0.0f)
                .key(ctx.anchor_key("fn-" + fn.label));
            rowel.child(std::move(mark));
            Element content = col().grow().gap(ctx.gap * 0.45f);
            for (const Block& b : fn.blocks) content.child(block(ctx, b));
            rowel.child(std::move(content));
            foot.child(std::move(rowel));
        }
        if (props.parts.footnotes) props.parts.footnotes(foot);
        root.child(std::move(foot));
    }

    if (props.parts.document) props.parts.document(root);
    if (type.max_width > 0.0f) {
        root.max_w(px(type.max_width));
        root.margin_auto_x();
    }

    // Clicks on inline links: the host handler decides, then the built-in
    // navigation, then the system opener for plain URLs.
    Ui* ui_ptr = &ui;
    const std::string key = ctx.key;
    const auto user = props.on_link;
    root.on_link([user, ui_ptr, key, anchors](std::string_view href) -> bool {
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
                if (hash != std::string_view::npos) event.fragment = std::string(rest.substr(hash + 1));
            } else if (tag) {
                event.kind = LinkKind::Tag;
                event.target = std::string(rest);
            } else {
                event.kind = LinkKind::Footnote;
                event.target = std::string(rest);
            }
            event.href = std::string(rest);
        } else if (!href.empty() && href.front() == '#') {
            event.kind = LinkKind::Anchor;
            event.href = std::string(href);
            event.target = std::string(href.substr(1));
        } else {
            event.kind = LinkKind::External;
            event.href = std::string(href);
            event.target = event.href;
        }
        if (user && user(event)) return true;
        if (event.kind == LinkKind::Anchor) {
            std::string target = event.target;
            if (!target.empty() && target.front() == '#') target.erase(0, 1);
            if (target.empty()) return false;
            if (ui_ptr->scroll_into_view(key + "#" + target, 8.0f)) return true;
            const auto it = anchors->find(target);
            if (it == anchors->end()) return false;
            ui_ptr->set_scroll_offset(key + "#scroll", std::max(0.0f, it->second - 8.0f));
            ui_ptr->request_repaint();
            return true;
        }
        if (event.kind == LinkKind::Footnote) {
            return ui_ptr->scroll_into_view(key + "#fn-" + event.target, 8.0f);
        }
        if (event.kind == LinkKind::Wiki || event.kind == LinkKind::Tag) return true;
        return false; // external: let the system opener handle it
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

Element outline(Ui& ui, const Document& doc, std::string_view key, int max_level) {
    const Theme& theme = ui.theme();
    Element col_el = col().w(pct(100.0f)).gap(1.0f);
    for (const Heading& h : doc.headings()) {
        if (h.level > max_level) continue;
        Element rowel = row().w(pct(100.0f)).items_center().gap(6.0f)
                            .pl(float(h.level - 1) * 14.0f).rounded(6.0f)
                            .px(6.0f).py(3.0f);
        Element label = text(h.text);
        label.text_size(theme.font_size * (h.level == 1 ? 0.95f : 0.88f))
            .font_weight(h.level <= 2 ? FontWeight::SemiBold : FontWeight::Regular)
            .text_color(h.level <= 2 ? theme.fg : theme.fg_muted)
            .text_wrap(TextWrap::Ellipsis).grow().text_selectable(false)
            .disable_cursor(Cursor::IBeam);
        rowel.child(std::move(label));
        Ui* ui_ptr = &ui;
        const std::string k = std::string(key) + "#" + h.id;
        rowel.cursor(Cursor::Hand).on_click([ui_ptr, k]() { ui_ptr->scroll_into_view(k, 12.0f); });
        col_el.child(std::move(rowel));
    }
    return col_el;
}

} // namespace bamboo::markdown::ui