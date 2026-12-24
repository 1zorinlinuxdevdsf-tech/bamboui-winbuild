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

// Small pieces the block builders share: callout colors/titles/icons and
// block-level images (a paragraph that is only an image).

#include "MarkdownUi.hpp"
#include "../logic/MarkdownLogic.hpp"

#include <bamboo/ui/cursor.hpp>

#include <algorithm>
#include <cctype>

namespace bamboo::markdown::ui {

namespace {

std::string lower_copy(std::string_view s) {
    std::string out(s);
    for (char& c : out) c = char(std::tolower(static_cast<unsigned char>(c)));
    return out;
}

bool remote(std::string_view src) {
    return src.substr(0, 7) == "http://" || src.substr(0, 8) == "https://" ||
           src.substr(0, 6) == "data:";
}

std::string join_path(std::string_view base, std::string_view src) {
    if (base.empty() || src.empty() || src.front() == '/') return std::string(src);
    std::string out(base);
    if (out.back() != '/') out.push_back('/');
    out += src;
    return out;
}

Element fallback_image(const Ctx& ctx, const Inline& n) {
    Element box = col().w(pct(100.0f)).items_center().gap(4.0f).rounded(ctx.theme.radius_md)
                      .border(1.0f, ctx.border).bg(with_alpha(ctx.surface, 0.5f))
                      .py(ctx.size * 1.4f).px(ctx.size);
    Element glyph = text("\u25A3");
    glyph.text_size(ctx.size * 1.5f).text_color(ctx.muted).text_selectable(false)
        .disable_cursor(Cursor::IBeam);
    box.child(std::move(glyph));
    Element alt = text(n.text.empty() ? n.href : n.text);
    alt.text_size(ctx.size * 0.9f).font_family(ctx.family).text_color(ctx.muted)
        .text_align(TextAlign::Center);
    box.child(std::move(alt));
    return box;
}

// Nested embeds: a note that embeds a note that embeds a note stops at
// ViewProps::embed_depth. The depth is per build thread; view() is synchronous.
thread_local int g_embed_depth = 0;

} // namespace

Element embed_block(Ctx& ctx, const Inline& n) {
    std::optional<std::string> body;
    if (ctx.props.resolve_embed && g_embed_depth < ctx.props.embed_depth) {
        body = ctx.props.resolve_embed(n.href);
    }
    if (!body) {
        return paragraph_text(ctx, std::vector<Inline>{n}, ctx.size, FontWeight::Regular, ctx.text);
    }
    Element box = col().w(pct(100.0f)).rounded(ctx.theme.radius_md)
                      .border(1.0f, ctx.border).bg(with_alpha(ctx.surface, 0.35f));
    Element head = row().w(pct(100.0f)).items_center().gap(ctx.size * 0.35f)
                       .px(ctx.size * 0.7f).py(ctx.size * 0.35f);
    Element badge = text("\u25A3 " + (n.text.empty() ? n.href : n.text));
    badge.text_size(ctx.size * 0.82f).font_family(ctx.family).text_color(ctx.muted)
        .text_selectable(false).disable_cursor(Cursor::IBeam);
    head.child(std::move(badge));
    box.child(std::move(head));

    ViewProps nested;
    nested.source = *body;
    nested.key = ctx.key + "#embed:" + std::to_string(ctx.index++) + ":" + n.href;
    nested.options = ctx.props.options;
    nested.typography = ctx.props.typography;
    nested.parts = ctx.props.parts;
    nested.on_link = ctx.props.on_link;
    nested.on_task_toggle = ctx.props.on_task_toggle;
    nested.resolve_embed = ctx.props.resolve_embed;
    nested.resolve_image = ctx.props.resolve_image;
    nested.base_path = ctx.props.base_path;
    nested.embed_depth = ctx.props.embed_depth;
    nested.selectable = ctx.props.selectable;
    nested.streaming = ctx.props.streaming;
    nested.streaming_caret = ctx.props.streaming_caret;
    nested.streaming_svg = ctx.props.streaming_svg;
    nested.streaming_svg_width = ctx.props.streaming_svg_width;
    nested.streaming_svg_height = ctx.props.streaming_svg_height;
    nested.streaming_color = ctx.props.streaming_color;
    nested.line_numbers = ctx.props.line_numbers;
    nested.copy_button = ctx.props.copy_button;
    nested.highlight = ctx.props.highlight;
    nested.show_properties = ctx.props.show_properties;
    nested.footnotes_section = ctx.props.footnotes_section;
    nested.typography.block_gap = ctx.props.typography.block_gap;
    ++g_embed_depth;
    Element inner = view(ctx.ui, nested);
    --g_embed_depth;
    Element content = col().w(pct(100.0f)).pl(ctx.size * 0.75f).pr(ctx.size * 0.5f)
                          .pb(ctx.size * 0.5f);
    content.child(std::move(inner));
    box.child(std::move(content));
    return box;
}

Element block_editor(Ctx& ctx, const Block& b) {
    const size_t begin = b.range.begin;
    const size_t end = std::min<size_t>(b.range.end, ctx.source.size());
    const std::string raw(ctx.source.substr(begin, end - begin));
    const std::string sk = ctx.key;
    const std::string ek = sk + "#edit:" + std::to_string(begin);

    float size = ctx.size;
    FontWeight weight = FontWeight::Regular;
    float weight_num = 0.0f;
    std::string family = ctx.family;
    if (b.kind == BlockKind::Heading) {
        const int i = std::clamp(b.level, 1, 6) - 1;
        size = ctx.size * ctx.props.typography.heading_scale[size_t(i)];
        weight = ctx.props.typography.heading_weight;
        weight_num = ctx.props.typography.heading_weight_num;
    } else if (b.kind == BlockKind::CodeBlock) {
        size = ctx.code_size;
        family = ctx.code_family;
    }

    Element editor = text(raw);
    editor.editable(true).multiline(true).key(ek)
        .text_size(size).font_family(family).font_weight(weight)
        .text_color(ctx.text).leading(ctx.line_height)
        .px(6.0f).py(4.0f).rounded(ctx.theme.radius_sm)
        .bg(with_alpha(ctx.theme.primary, 0.06f))
        .border(1.0f, with_alpha(ctx.theme.primary, 0.35f));
    if (weight_num > 0.0f) editor.font_weight_num(weight_num);

    Ui* ui = &ctx.ui;
    auto on_edit = ctx.props.on_edit;
    editor.on_text_change([ui, on_edit, sk](const std::string& value) {
        if (!on_edit) return;
        int edit_begin = ui->state().get_int(sk + "#edit_begin", 0);
        int edit_end = ui->state().get_int(sk + "#edit_end", edit_begin);
        if (edit_begin < 0) edit_begin = 0;
        if (edit_end < edit_begin) edit_end = edit_begin;
        on_edit(uint32_t(edit_begin), uint32_t(edit_end), value);
        ui->state().set_int(sk + "#edit_end", edit_begin + int(value.size()));
        ui->request_repaint();
    });
    editor.on_escape([ui, sk]() {
        ui->state().set_int(sk + "#editing", -1);
        ui->request_repaint();
    });
    return editor;
}

Element image_block(Ctx& ctx, const Inline& n) {
    std::string src = n.href;
    if (ctx.props.resolve_image) src = ctx.props.resolve_image(n.href);
    else if (!remote(n.href) && !ctx.props.base_path.empty() && n.href.front() != '/') {
        src = join_path(ctx.props.base_path, n.href);
    }
    if (remote(src)) return fallback_image(ctx, n);
    int w = 0, h = 0;
    if (!detail::image_size(src, w, h)) return fallback_image(ctx, n);
    const float aspect = float(w) / float(std::max(1, h));
    const float max_h = 460.0f;
    Element holder = col().w(pct(100.0f)).items_center();
    Element image = div().image_path(src).image_fit(ImageFit::Contain).rounded(ctx.theme.radius_md)
                        .border(1.0f, with_alpha(ctx.border, 0.6f));
    if (aspect >= 1.0f) {
        image.w(pct(100.0f)).aspect_ratio(aspect);
    } else {
        const float height = std::min(max_h, 640.0f * std::max(0.2f, 1.0f));
        image.h(px(std::min(max_h, height))).w(px(std::min(max_h, height) * aspect));
    }
    if (ctx.props.parts.image) ctx.props.parts.image(image);
    holder.child(std::move(image));
    return holder;
}

Color callout_color(const std::string& type, const Theme& theme) {
    const std::string t = lower_copy(type);
    if (t == "tip" || t == "hint" || t == "success" || t == "check" || t == "done") {
        return theme.success.visible() ? theme.success : rgb(0x30C46B);
    }
    if (t == "warning" || t == "caution" || t == "attention") return rgb(0xE0A400);
    if (t == "danger" || t == "error" || t == "failure" || t == "fail" || t == "bug" ||
        t == "missing") {
        return theme.danger.visible() ? theme.danger : rgb(0xF05252);
    }
    if (t == "question" || t == "help" || t == "faq") return rgb(0xA78BFA);
    if (t == "quote" || t == "cite" || t == "example") return theme.fg_muted;
    if (t == "todo" || t == "abstract" || t == "summary" || t == "tldr") return rgb(0x8B9DFF);
    return theme.primary.visible() ? theme.primary : rgb(0x4C8DFF);
}

std::string_view callout_title(const std::string& type) {
    const std::string t = lower_copy(type);
    if (t == "note") return "Note";
    if (t == "tip") return "Tip";
    if (t == "warning") return "Warning";
    if (t == "danger") return "Danger";
    if (t == "info") return "Info";
    if (t == "todo") return "Todo";
    if (t == "success") return "Success";
    if (t == "failure" || t == "fail") return "Failure";
    if (t == "question" || t == "help" || t == "faq") return "Question";
    if (t == "quote" || t == "cite") return "Quote";
    if (t == "example") return "Example";
    if (t == "abstract" || t == "summary" || t == "tldr") return "Summary";
    if (t == "bug") return "Bug";
    if (t == "caution") return "Caution";
    if (t == "attention") return "Attention";
    if (t == "error") return "Error";
    if (t == "hint") return "Hint";
    return type;
}

std::string_view callout_icon(const std::string& type) {
    const std::string t = lower_copy(type);
    if (t == "tip" || t == "hint") return "\u2726";
    if (t == "warning" || t == "caution" || t == "attention") return "\u26A0";
    if (t == "danger" || t == "error" || t == "failure" || t == "fail" || t == "missing") {
        return "\u26D4";
    }
    if (t == "success" || t == "check" || t == "done") return "\u2713";
    if (t == "question" || t == "help" || t == "faq") return "?";
    if (t == "quote" || t == "cite") return "\u275D";
    if (t == "example") return "\u25B8";
    if (t == "todo") return "\u2611";
    if (t == "bug") return "\u25CF";
    if (t == "abstract" || t == "summary" || t == "tldr") return "\u25A4";
    return "\u24D8";
}

std::string default_callout_title(const std::string& type) {
    return std::string(callout_title(type));
}

} // namespace bamboo::markdown::ui