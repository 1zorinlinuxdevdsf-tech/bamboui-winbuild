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

// Fenced code: framed box with language header, Copy button, optional line
// numbers, Wrap toggle, visible scrollbars (including vertical+horizontal
// when code_max_height is set), cached tree-sitter/provider/extension/builtin
// tokens and host render_code hooks.

#include "MarkdownUi.hpp"
#include "../logic/MarkdownLogic.hpp"
#include "../syntax/highlight_internal.hpp"
#include "../syntax/syntax_internal.hpp"

#include <bamboo/ui/cursor.hpp>

#include <algorithm>
#include <cmath>

namespace bamboo::markdown::ui {

namespace {

struct Palette {
    Color keyword, type, function, string, number, comment, constant, op, punctuation,
        property, tag, attribute, inserted, deleted, heading;
};

Palette palette_for(const Theme& theme, const SyntaxColors& custom) {
    const float lum = (0.2126f * float(theme.bg.r) + 0.7152f * float(theme.bg.g) +
                       0.0722f * float(theme.bg.b)) / 255.0f;
    Palette p = lum > 0.55f
                    ? Palette{rgb(0xA626A4), rgb(0xC18401), rgb(0x4078F2), rgb(0x50A14F),
                              rgb(0x986801), rgb(0xA0A1A7), rgb(0x986801), rgb(0x0184BC),
                              rgb(0x696C77), rgb(0x0084B4), rgb(0xE45649), rgb(0x986801),
                              rgb(0x50A14F), rgb(0xE45649), rgb(0x4078F2)}
                    : Palette{rgb(0xC792EA), rgb(0xFFCB6B), rgb(0x82AAFF), rgb(0xC3E88D),
                              rgb(0xF78C6C), rgb(0x7F8C98), rgb(0xF78C6C), rgb(0x89DDFF),
                              rgb(0xA6ACCD), rgb(0x80CBC4), rgb(0xF07178), rgb(0xFFCB6B),
                              rgb(0xC3E88D), rgb(0xFF5370), rgb(0x82AAFF)};
    if (custom.keyword.visible()) p.keyword = custom.keyword;
    if (custom.type.visible()) p.type = custom.type;
    if (custom.function.visible()) p.function = custom.function;
    if (custom.string.visible()) p.string = custom.string;
    if (custom.number.visible()) p.number = custom.number;
    if (custom.comment.visible()) p.comment = custom.comment;
    if (custom.constant.visible()) p.constant = custom.constant;
    if (custom.op.visible()) p.op = custom.op;
    if (custom.punctuation.visible()) p.punctuation = custom.punctuation;
    if (custom.property.visible()) p.property = custom.property;
    if (custom.tag.visible()) p.tag = custom.tag;
    if (custom.attribute.visible()) p.attribute = custom.attribute;
    if (custom.inserted.visible()) p.inserted = custom.inserted;
    if (custom.deleted.visible()) p.deleted = custom.deleted;
    if (custom.heading.visible()) p.heading = custom.heading;
    return p;
}

Color token_color(const Palette& p, TokenKind kind) {
    switch (kind) {
        case TokenKind::Keyword: return p.keyword;
        case TokenKind::Type: return p.type;
        case TokenKind::Function: return p.function;
        case TokenKind::String: return p.string;
        case TokenKind::Number: return p.number;
        case TokenKind::Comment: return p.comment;
        case TokenKind::Constant: return p.constant;
        case TokenKind::Operator: return p.op;
        case TokenKind::Punctuation: return p.punctuation;
        case TokenKind::Property: return p.property;
        case TokenKind::Tag: return p.tag;
        case TokenKind::Attribute: return p.attribute;
        case TokenKind::Inserted: return p.inserted;
        case TokenKind::Deleted: return p.deleted;
        case TokenKind::Heading: return p.heading;
        case TokenKind::Plain: break;
    }
    return colors::transparent;
}

std::vector<TextRun> runs_for(const Ctx& ctx, const std::string& code,
                              const std::vector<Token>& tokens, const Palette& palette) {
    std::vector<TextRun> runs;
    size_t at = 0;
    for (const Token& token : tokens) {
        if (token.begin > at) {
            TextRun gap;
            gap.text = code.substr(at, token.begin - at);
            gap.font_family = ctx.code_family;
            runs.push_back(std::move(gap));
        }
        const size_t begin = std::max(at, size_t(token.begin));
        const size_t end = std::min(code.size(), size_t(token.end));
        if (end > begin) {
            TextRun run;
            run.text = code.substr(begin, end - begin);
            run.font_family = ctx.code_family;
            const Color color = token_color(palette, token.kind);
            if (color.visible()) run.color = color;
            runs.push_back(std::move(run));
        }
        at = std::max(at, end);
    }
    if (at < code.size()) {
        TextRun rest;
        rest.text = code.substr(at);
        rest.font_family = ctx.code_family;
        runs.push_back(std::move(rest));
    }
    if (runs.empty() && !code.empty()) {
        TextRun run;
        run.text = code;
        run.font_family = ctx.code_family;
        runs.push_back(std::move(run));
    }
    return runs;
}

Element wrap_button(Ctx& ctx, const std::string& wrap_key, bool wrapped) {
    Element button = div().px(8.0f).py(3.0f).rounded(ctx.theme.radius_sm)
                         .bg(wrapped ? with_alpha(ctx.theme.primary, 0.18f)
                                     : with_alpha(ctx.surface, 0.7f))
                         .cursor(Cursor::Hand);
    Element label_el = text(label_with_fallback(ctx, "code_wrap", "Wrap"));
    label_el.text_size(ctx.size * 0.72f).font_family(ctx.family)
        .text_color(wrapped ? ctx.theme.primary : ctx.muted)
        .text_selectable(false).disable_cursor(Cursor::IBeam);
    button.child(std::move(label_el));
    Ui* ui = &ctx.ui;
    button.on_click([ui, wrap_key, wrapped]() {
        ui->state().set_int(wrap_key, wrapped ? 0 : 1);
        ui->request_repaint();
    });
    return button;
}

} // namespace

Element code_block(Ctx& ctx, const Block& b) {
    const std::string key = ctx.block_state("code", b);
    CodeBlockInfo info{b.info, b.text, b.range};
    if (!b.info.empty()) {
        const auto hook = ctx.props.render_code.find(b.info);
        if (hook != ctx.props.render_code.end() && hook->second) {
            return hook->second(ctx.ui, info);
        }
        if (auto ext = detail::find_fence_renderer(b.info, ctx.props.extensions)) {
            return ext(ctx.ui, info);
        }
    }

    Element box = col().w(pct(100.0f)).rounded(ctx.theme.radius_md)
                      .bg(with_alpha(ctx.surface, 0.75f)).border(1.0f, ctx.border).clip();
    Element header = row().w(pct(100.0f)).items_center().justify_between().gap(6.0f)
                         .px(ctx.size * 0.75f).py(ctx.size * 0.35f)
                         .bg(with_alpha(ctx.code_bg, 0.55f));
    Element language = text(b.info.empty() ? label(ctx, "code") : b.info);
    language.text_size(ctx.size * 0.74f).font_family(ctx.code_family).text_color(ctx.muted)
        .text_selectable(false).disable_cursor(Cursor::IBeam);
    header.child(std::move(language));
    Element actions = row().items_center().gap(4.0f);
    const std::string wrap_key = ctx.block_state("code_wrap", b);
    const bool wrapped = ctx.ui.state().get_int(wrap_key, ctx.props.code_wrap ? 1 : 0) != 0;
    actions.child(wrap_button(ctx, wrap_key, wrapped));
    if (ctx.props.copy_button) {
        actions.child(copy_button(ctx, b.text, ctx.block_state("copied_code", b), "copy"));
    }
    header.child(std::move(actions));
    if (ctx.props.parts.code_header) ctx.props.parts.code_header(header);
    box.child(std::move(header));

    std::vector<Token> tokens;
    if (!b.text.empty() && ctx.props.highlight) {
        if (ctx.props.highlighter) {
            tokens = ctx.props.highlighter(b.info, b.text);
        } else {
            tokens = detail::highlight_cached(b.info, b.text, ctx.props.syntax_provider,
                                              ctx.props.extensions);
        }
    }
    const Palette palette = palette_for(ctx.theme, ctx.props.typography.syntax);
    std::vector<TextRun> runs = runs_for(ctx, b.text, tokens, palette);

    Element body = row().w(pct(100.0f)).items_start().gap(0.0f);
    if (ctx.props.line_numbers) {
        std::string numbers;
        int lines = 1;
        for (char c : b.text) lines += c == '\n';
        for (int i = 1; i <= lines; ++i) {
            numbers += std::to_string(i);
            if (i != lines) numbers.push_back('\n');
        }
        Element gutter = text(numbers);
        gutter.text_size(ctx.code_size).font_family(ctx.code_family).text_color(ctx.muted)
            .leading(ctx.code_line).text_align(TextAlign::End).text_selectable(false)
            .disable_cursor(Cursor::IBeam).px(ctx.size * 0.55f).py(ctx.size * 0.5f)
            .shrink(0.0f);
        body.child(std::move(gutter));
    }
    Element code = text(b.text);
    if (!runs.empty()) code.text_runs(std::move(runs));
    code.text_size(ctx.code_size).font_family(ctx.code_family).text_color(ctx.text)
        .leading(ctx.code_line).px(ctx.size * 0.7f).py(ctx.size * 0.5f)
        .text_selectable(ctx.props.selectable)
        .text_wrap(wrapped ? TextWrap::Wrap : TextWrap::NoWrap);
    if (!ctx.props.selectable) code.disable_cursor(Cursor::IBeam);

    auto with_scroll = [&](bool vertical_cap, bool need_horizontal, std::string_view suffix) {
        Element scroller = col().grow().scroll_enabled(true)
                               .scroll_key(key + "#" + std::string(suffix));
        ScrollOptions so;
        so.enabled = true;
        so.mode = ScrollbarMode::Auto;
        so.mode_x = need_horizontal ? ScrollbarMode::Auto : ScrollbarMode::Hidden;
        so.axis = need_horizontal ? (vertical_cap ? ScrollAxis::Both : ScrollAxis::Horizontal)
                                  : ScrollAxis::Vertical;
        so.reserve_space = need_horizontal || vertical_cap;
        if (vertical_cap) {
            scroller.h(px(ctx.props.code_max_height));
        }
        if (!need_horizontal) scroller.w(pct(100.0f));
        scroller.scroll_options(so).child(std::move(code));
        return scroller;
    };

    Element scroller;
    if (ctx.props.code_max_height > 0.0f) {
        scroller = with_scroll(true, !wrapped, "code");
    } else if (!wrapped) {
        scroller = with_scroll(false, true, "h");
    } else {
        Element wrap_col = col().w(pct(100.0f));
        wrap_col.child(std::move(code));
        scroller = std::move(wrap_col);
    }
    if (ctx.props.parts.code_body) ctx.props.parts.code_body(scroller);
    body.child(std::move(scroller));
    box.child(std::move(body));
    box.key(ctx.block_key(b));
    if (ctx.props.parts.code_block) ctx.props.parts.code_block(box);
    return box;
}

} // namespace bamboo::markdown::ui
