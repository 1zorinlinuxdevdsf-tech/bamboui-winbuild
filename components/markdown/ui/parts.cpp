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

// Shared block parts: the data-driven callout table, container boxes, embeds
// (with full ViewProps propagation and an RAII depth guard) and the raw block
// editor. Callout colors/titles/icons come from tables, never per-type code.

#include "MarkdownUi.hpp"
#include "../logic/MarkdownLogic.hpp"

#include <bamboo/ui/cursor.hpp>

#include <algorithm>
#include <array>
#include <cctype>
#include <optional>

namespace bamboo::markdown::ui {

namespace {

std::string lower_copy(std::string_view s) {
    std::string out(s);
    for (char& c : out) c = char(std::tolower(static_cast<unsigned char>(c)));
    return out;
}

struct IconEntry {
    std::string_view name;
    std::string_view svg;
};
constexpr IconEntry kCalloutIcons[] = {
    {"note", R"SVG(<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" stroke-linejoin="round"><circle cx="12" cy="12" r="9"/><path d="M12 11v5.2"/><circle cx="12" cy="7.9" r="1.05" fill="currentColor" stroke="none"/></svg>)SVG"},
    {"tip", R"SVG(<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" stroke-linejoin="round"><path d="M12 3.2c.75 4.9 3.7 7.85 8.6 8.6-4.9.75-7.85 3.7-8.6 8.6-.75-4.9-3.7-7.85-8.6-8.6 4.9-.75 7.85-3.7 8.6-8.6Z"/></svg>)SVG"},
    {"warning", R"SVG(<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" stroke-linejoin="round"><path d="M12 4.4 20.8 19.2H3.2L12 4.4Z"/><path d="M12 9.6v4.4"/><circle cx="12" cy="16.7" r="1" fill="currentColor" stroke="none"/></svg>)SVG"},
    {"danger", R"SVG(<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" stroke-linejoin="round"><circle cx="12" cy="12" r="9"/><path d="M12 7.2v6"/><circle cx="12" cy="16.6" r="1" fill="currentColor" stroke="none"/></svg>)SVG"},
    {"check", R"SVG(<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" stroke-linejoin="round"><circle cx="12" cy="12" r="9"/><path d="m8 12.4 2.7 2.7 5.3-5.5"/></svg>)SVG"},
    {"question", R"SVG(<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" stroke-linejoin="round"><circle cx="12" cy="12" r="9"/><path d="M9.4 9.3a2.7 2.7 0 1 1 3.8 2.5c-.8.4-1.2 1-1.2 1.9"/><circle cx="12" cy="16.7" r="1" fill="currentColor" stroke="none"/></svg>)SVG"},
    {"example", R"SVG(<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" stroke-linejoin="round"><circle cx="12" cy="12" r="9"/><path d="m10 8.7 5.2 3.3-5.2 3.3V8.7Z"/></svg>)SVG"},
    {"todo", R"SVG(<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" stroke-linejoin="round"><rect x="4" y="4" width="16" height="16" rx="3"/><path d="m8 12.2 2.7 2.7 5.3-5.6"/></svg>)SVG"},
    {"summary", R"SVG(<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" stroke-linejoin="round"><rect x="5" y="3.8" width="14" height="16.4" rx="2.2"/><path d="M8.5 8.8h7M8.5 12.2h7M8.5 15.6h4"/></svg>)SVG"},
    {"quote", R"SVG(<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 24 24" fill="currentColor" stroke="none"><path d="M9.6 7.4C6.8 8.6 5.2 10.8 5.2 13.7V17h4.6v-4.6H7.9c0-1.4.8-2.5 2.3-3.2l-.6-1.8Zm9.2 0c-2.8 1.2-4.4 3.4-4.4 6.3V17h4.6v-4.6h-1.9c0-1.4.8-2.5 2.3-3.2l-.6-1.8Z"/></svg>)SVG"},
};

enum class CalloutColorRole : uint8_t { Primary, Success, Danger, Muted, Literal };

struct CalloutSpec {
    std::string_view type;
    std::string_view title;
    std::string_view icon;
    CalloutColorRole role;
    uint32_t rgb;
};

// Data table: every alias maps to its title, icon name and color role.
constexpr CalloutSpec kCalloutSpecs[] = {
    {"note", "Note", "note", CalloutColorRole::Primary, 0},
    {"info", "Info", "note", CalloutColorRole::Primary, 0},
    {"tip", "Tip", "tip", CalloutColorRole::Success, 0},
    {"hint", "Hint", "tip", CalloutColorRole::Success, 0},
    {"success", "Success", "check", CalloutColorRole::Success, 0},
    {"check", "Check", "check", CalloutColorRole::Success, 0},
    {"done", "Done", "check", CalloutColorRole::Success, 0},
    {"warning", "Warning", "warning", CalloutColorRole::Literal, 0xE0A400},
    {"caution", "Caution", "warning", CalloutColorRole::Literal, 0xE0A400},
    {"attention", "Attention", "warning", CalloutColorRole::Literal, 0xE0A400},
    {"danger", "Danger", "danger", CalloutColorRole::Danger, 0},
    {"error", "Error", "danger", CalloutColorRole::Danger, 0},
    {"failure", "Failure", "danger", CalloutColorRole::Danger, 0},
    {"fail", "Fail", "danger", CalloutColorRole::Danger, 0},
    {"missing", "Missing", "danger", CalloutColorRole::Danger, 0},
    {"bug", "Bug", "danger", CalloutColorRole::Danger, 0},
    {"question", "Question", "question", CalloutColorRole::Literal, 0xA78BFA},
    {"help", "Help", "question", CalloutColorRole::Literal, 0xA78BFA},
    {"faq", "FAQ", "question", CalloutColorRole::Literal, 0xA78BFA},
    {"important", "Important", "warning", CalloutColorRole::Literal, 0xA78BFA},
    {"quote", "Quote", "quote", CalloutColorRole::Muted, 0},
    {"cite", "Cite", "quote", CalloutColorRole::Muted, 0},
    {"example", "Example", "example", CalloutColorRole::Muted, 0},
    {"todo", "Todo", "todo", CalloutColorRole::Literal, 0x8B9DFF},
    {"abstract", "Abstract", "summary", CalloutColorRole::Literal, 0x8B9DFF},
    {"summary", "Summary", "summary", CalloutColorRole::Literal, 0x8B9DFF},
    {"tldr", "TL;DR", "summary", CalloutColorRole::Literal, 0x8B9DFF},
};

const CalloutSpec* find_callout(std::string_view type) {
    const std::string t = lower_copy(type);
    for (const CalloutSpec& spec : kCalloutSpecs) {
        if (spec.type == t) return &spec;
    }
    return nullptr;
}

std::string_view icon_svg_for(std::string_view name) {
    for (const IconEntry& entry : kCalloutIcons) {
        if (entry.name == name) return entry.svg;
    }
    return kCalloutIcons[0].svg;
}

// RAII guard shared by nested embeds; thread_local keeps view() synchronous.
struct EmbedDepthGuard {
    int& depth;
    explicit EmbedDepthGuard(int& d) : depth(d) { ++depth; }
    ~EmbedDepthGuard() { --depth; }
    EmbedDepthGuard(const EmbedDepthGuard&) = delete;
    EmbedDepthGuard& operator=(const EmbedDepthGuard&) = delete;
};

thread_local int g_embed_depth = 0;

} // namespace

void inherit_view_props(const ViewProps& from, ViewProps& to) {
    // Copy every property, part, callback, policy and extension in one place
    // so embeds never drift from the parent view's configuration.
    to = from;
}

Color callout_color(const std::string& type, const Theme& theme) {
    const CalloutSpec* spec = find_callout(type);
    if (!spec) return theme.primary.visible() ? theme.primary : rgb(0x4C8DFF);
    switch (spec->role) {
        case CalloutColorRole::Primary:
            return theme.primary.visible() ? theme.primary : rgb(0x4C8DFF);
        case CalloutColorRole::Success:
            return theme.success.visible() ? theme.success : rgb(0x30C46B);
        case CalloutColorRole::Danger:
            return theme.danger.visible() ? theme.danger : rgb(0xF05252);
        case CalloutColorRole::Muted:
            return theme.fg_muted;
        case CalloutColorRole::Literal:
            return rgb(spec->rgb);
    }
    return theme.primary;
}

std::string_view callout_title(const std::string& type) {
    if (const CalloutSpec* spec = find_callout(type)) return spec->title;
    return type;
}

std::string callout_icon(const std::string& type) {
    if (const CalloutSpec* spec = find_callout(type)) return std::string(icon_svg_for(spec->icon));
    return std::string(icon_svg_for("note"));
}

std::string default_callout_title(const std::string& type) {
    return std::string(callout_title(type));
}

Element callout_box(Ctx& ctx, const Block& b, int depth) {
    const Color accent = callout_color(b.info, ctx.theme);
    const std::vector<Inline> title_inlines = [&] {
        if (!b.inlines.empty()) return b.inlines;
        Inline t;
        const std::string fallback = default_callout_title(b.info);
        t.text = label_with_fallback(ctx, "callout." + b.info, fallback);
        return std::vector<Inline>{t};
    }();
    const int fold_default = b.fold < 0 ? 1 : 0;
    const int folded = ctx.fold(b, fold_default);
    const std::string fold_key = ctx.block_state("fold", b);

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
    Element title = paragraph_text(ctx, title_inlines, ctx.size, FontWeight::SemiBold, accent,
                                   ctx.props.selectable);
    title.grow();
    if (ctx.props.parts.callout_title) ctx.props.parts.callout_title(title);
    head.child(std::move(title));
    if (b.fold != 0) {
        Ui* ui = &ctx.ui;
        const int next = folded ? 0 : 1;
        Element chevron = text(folded ? "\u25BE" : "\u25B8");
        chevron.text_size(ctx.size).text_color(accent).text_selectable(false)
            .disable_cursor(Cursor::IBeam).cursor(Cursor::Hand).px(4.0f)
            .on_click([ui, fold_key, next]() {
                ui->state().set_int(fold_key, next);
                ui->request_repaint();
            });
        head.child(std::move(chevron));
    }
    if (ctx.props.parts.callout_head) ctx.props.parts.callout_head(head);
    body.child(std::move(head));
    if (!folded) {
        Element content = col().w(pct(100.0f)).gap(ctx.gap * 0.5f);
        if (has_icon) content.pl(icon_side + icon_gap);
        for (const Block& child : b.children) content.child(block(ctx, child, depth + 1));
        body.child(std::move(content));
    }
    box.child(std::move(body));
    box.key(ctx.block_key(b));
    if (ctx.props.parts.callout) ctx.props.parts.callout(box);
    const auto by_type = ctx.props.parts.callout_type.find(b.info);
    if (by_type != ctx.props.parts.callout_type.end() && by_type->second) by_type->second(box);
    return box;
}

Element container_box(Ctx& ctx, const Block& b, int depth) {
    const Color accent = callout_color(b.info, ctx.theme);
    Element box = col().w(pct(100.0f)).rounded(ctx.theme.radius_md)
                      .border(1.0f, with_alpha(accent, 0.35f)).bg(with_alpha(ctx.surface, 0.45f))
                      .pl(3.0f);
    if (!b.inlines.empty()) {
        Element title = paragraph_text(ctx, b.inlines, ctx.size, FontWeight::SemiBold, accent,
                                       ctx.props.selectable);
        title.px(ctx.size * 0.7f).pt(ctx.size * 0.35f);
        box.child(std::move(title));
    } else if (!b.text.empty()) {
        Element title = paragraph_text(ctx, std::vector<Inline>{}, ctx.size, FontWeight::SemiBold,
                                       accent, ctx.props.selectable);
        box.child(std::move(title));
    }
    Element content = col().w(pct(100.0f)).gap(ctx.gap * 0.5f)
                          .px(ctx.size * 0.7f).pb(ctx.size * 0.5f);
    for (const Block& child : b.children) content.child(block(ctx, child, depth + 1));
    box.child(std::move(content));
    box.key(ctx.block_key(b));
    if (ctx.props.parts.container) ctx.props.parts.container(box);
    return box;
}

Element embed_block(Ctx& ctx, const Inline& n) {
    // ![[image.png]]: image embeds share the image pipeline.
    if (is_image_target(n.href)) {
        Inline image;
        image.kind = InlineKind::Image;
        image.href = n.href;
        image.text = n.text.empty() ? n.href : n.text;
        return image_block(ctx, image);
    }
    std::optional<std::string> body;
    if (ctx.props.resolve_embed && g_embed_depth < ctx.props.embed_depth) {
        body = ctx.props.resolve_embed(n.href);
    }
    if (!body) {
        std::vector<Inline> fallback{n};
        return paragraph_text(ctx, fallback, ctx.size, FontWeight::Regular, ctx.text,
                              ctx.props.selectable);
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
    inherit_view_props(ctx.props, nested);
    nested.source = *body;
    nested.document.reset();
    nested.key = ctx.key + "#embed:" + std::to_string(ctx.index++) + ":" + n.href;
    nested.scroll = false;
    nested.virtualize = false;
    nested.editing = false;
    nested.live_preview = false;
    nested.streaming = false;
    nested.embed_depth = ctx.props.embed_depth;
    Element inner;
    {
        const EmbedDepthGuard guard(g_embed_depth);
        inner = view(ctx.ui, nested);
    }
    Element content = col().w(pct(100.0f)).pl(ctx.size * 0.75f).pr(ctx.size * 0.5f)
                          .pb(ctx.size * 0.5f);
    content.child(std::move(inner));
    box.child(std::move(content));
    return box;
}

Element block_editor(Ctx& ctx, const Block& b) {
    const size_t begin = std::min<size_t>(b.range.begin, ctx.source.size());
    const size_t end = std::min<size_t>(b.range.end, ctx.source.size());
    const std::string raw(ctx.source.substr(begin, end - begin));
    const std::string sk = ctx.key;
    const int session = ctx.ui.state().get_int(sk + "#edit_session", 0);
    const std::string ek = sk + "#edit:" + std::to_string(session);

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

} // namespace bamboo::markdown::ui
