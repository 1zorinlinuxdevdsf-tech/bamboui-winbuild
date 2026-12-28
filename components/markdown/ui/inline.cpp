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

// Inline tree -> TextRuns. The same style stack the renderer already knows
// (weight, italic, underline, strike, code, chip, link) plus the run font
// family and run backgrounds (inline code uses Typography::code_bg,
// highlights use mark_bg). Every inline kind is traversed recursively and
// runs always cover the plain string byte-for-byte.

#include "MarkdownUi.hpp"

#include <bamboo/ui/cursor.hpp>
#include "../syntax/unicode.hpp"

#include <algorithm>
#include <cctype>

namespace bamboo::markdown::ui {

namespace {

const char* kSuperscript[] = {"⁰", "¹", "²", "³", "⁴", "⁵", "⁶", "⁷", "⁸", "⁹"};
const char* kSubscript[] = {"₀", "₁", "₂", "₃", "₄", "₅", "₆", "₇", "₈", "₉"};

std::string to_scripts(std::string_view text, bool sup) {
    std::string out;
    for (char c : text) {
        if (c >= '0' && c <= '9') {
            out += sup ? kSuperscript[c - '0'] : kSubscript[c - '0'];
        } else if (sup && c == '+') {
            out += "⁺";
        } else if (sup && c == '-') {
            out += "⁻";
        } else if (sup && c == '=') {
            out += "⁼";
        } else if (sup && c == '(') {
            out += "⁽";
        } else if (sup && c == ')') {
            out += "⁾";
        } else if (sup && c == 'n') {
            out += "ⁿ";
        } else if (sup && c == 'i') {
            out += "ⁱ";
        } else if (sup && c == 'x') {
            out += "ˣ";
        } else {
            out += c;
        }
    }
    return out;
}

TextRun make_run(const Ctx& ctx, const Inherit& st, std::string_view text) {
    TextRun run;
    run.text = std::string(text);
    run.weight = st.weight;
    run.weight_num = st.weight_num;
    run.italic = st.italic;
    run.underline = st.underline;
    run.strikethrough = st.strikethrough;
    run.code = st.code;
    run.font_family = st.family;
    run.color = st.color.visible() ? st.color : colors::transparent;
    if (st.code) {
        run.background = ctx.code_bg;
        run.background_radius = 3.0f;
    } else if (st.mark) {
        run.background = ctx.mark_bg;
        run.background_radius = 2.5f;
    }
    return run;
}

void append_template_run(std::vector<TextRun>& runs, TextRun run, std::string& plain) {
    if (run.text.empty()) return;
    if (!runs.empty()) {
        TextRun& last = runs.back();
        const bool same = last.weight == run.weight && last.weight_num == run.weight_num &&
                          last.italic == run.italic && last.underline == run.underline &&
                          last.strikethrough == run.strikethrough && last.code == run.code &&
                          last.link == run.link && last.image == run.image &&
                          last.chip == run.chip && last.chip_color.r == run.chip_color.r &&
                          last.chip_color.g == run.chip_color.g &&
                          last.chip_color.b == run.chip_color.b &&
                          last.chip_color.a == run.chip_color.a &&
                          last.background.r == run.background.r &&
                          last.background.g == run.background.g &&
                          last.background.b == run.background.b &&
                          last.background.a == run.background.a &&
                          last.background_radius == run.background_radius &&
                          last.color.r == run.color.r && last.color.g == run.color.g &&
                          last.color.b == run.color.b && last.color.a == run.color.a &&
                          last.href == run.href && last.font_family == run.font_family;
        if (same) {
            last.text += run.text;
            plain += run.text;
            return;
        }
    }
    plain += run.text;
    runs.push_back(std::move(run));
}

// Emits text, splitting it into search-highlighted runs when a query is
// active. The concatenated run text stays identical to `text`.
void emit_text(const Ctx& ctx, std::vector<TextRun>& runs, std::string& plain,
               const TextRun& base, std::string_view text) {
    if (text.empty()) return;
    if (!ctx.search_enabled || ctx.search_query_lower.empty() || !ctx.search_bg.visible()) {
        TextRun run = base;
        run.text.assign(text);
        append_template_run(runs, std::move(run), plain);
        return;
    }
    auto lower_byte = [](char c) { return (c >= 'A' && c <= 'Z') ? char(c - 'A' + 'a') : c; };
    const std::string lowered = [&] {
        std::string folded = detail::unicode_casefold(text);
        if (folded.size() != text.size()) {
            folded.assign(text);
            for (char& c : folded) c = lower_byte(c);
        }
        return folded;
    }();
    size_t cursor = 0;
    while (cursor < text.size()) {
        const size_t hit = lowered.find(ctx.search_query_lower, cursor);
        if (hit == std::string::npos) {
            TextRun run = base;
            run.text.assign(text.substr(cursor));
            append_template_run(runs, std::move(run), plain);
            break;
        }
        if (hit > cursor) {
            TextRun run = base;
            run.text.assign(text.substr(cursor, hit - cursor));
            append_template_run(runs, std::move(run), plain);
        }
        TextRun hit_run = base;
        hit_run.text.assign(text.substr(hit, ctx.search_query_lower.size()));
        hit_run.background = ctx.search_bg;
        hit_run.background_radius = 2.0f;
        append_template_run(runs, std::move(hit_run), plain);
        cursor = hit + ctx.search_query_lower.size();
    }
}

void push_run(const Ctx& ctx, std::vector<TextRun>& runs, std::string& plain, const Inherit& st,
              std::string_view text, bool chip = false, Color chip_color = colors::transparent,
              bool link = false, std::string href = {}, Color color = colors::transparent,
              bool image = false) {
    if (text.empty()) return;
    TextRun base = make_run(ctx, st, text);
    if (color.visible()) base.color = color;
    base.chip = chip;
    base.chip_color = chip_color;
    base.link = link;
    base.href = std::move(href);
    base.image = image;
    if (base.chip && !base.chip_color.visible()) base.chip_color = ctx.tag_bg;
    emit_text(ctx, runs, plain, base, text);
}

} // namespace

void collect_runs(const Ctx& ctx, const std::vector<Inline>& inlines, const Inherit& base,
                  std::vector<TextRun>& runs, std::string& plain) {
    for (const Inline& n : inlines) {
        switch (n.kind) {
            case InlineKind::Text:
                push_run(ctx, runs, plain, base, n.text);
                break;
            case InlineKind::Strong: {
                Inherit st = base;
                st.weight = FontWeight::SemiBold;
                st.weight_num = 600.0f;
                collect_runs(ctx, n.children, st, runs, plain);
                break;
            }
            case InlineKind::Emphasis: {
                Inherit st = base;
                st.italic = true;
                collect_runs(ctx, n.children, st, runs, plain);
                break;
            }
            case InlineKind::Strikethrough: {
                Inherit st = base;
                st.strikethrough = true;
                collect_runs(ctx, n.children, st, runs, plain);
                break;
            }
            case InlineKind::Highlight: {
                // Recurse into every child kind (nested links, images,
                // emphasis, code, ...) while preserving the highlight style.
                Inherit st = base;
                st.mark = true;
                if (!n.children.empty()) {
                    collect_runs(ctx, n.children, st, runs, plain);
                } else if (!n.text.empty()) {
                    push_run(ctx, runs, plain, st, n.text);
                }
                break;
            }
            case InlineKind::Code: {
                Inherit st = base;
                st.code = true;
                st.family = ctx.code_family;
                // Inline code uses the themed background through TextRun::background.
                push_run(ctx, runs, plain, st, n.text);
                break;
            }
            case InlineKind::Link: {
                std::vector<TextRun> inner;
                std::string inner_plain;
                collect_runs(ctx, n.children, base, inner, inner_plain);
                for (TextRun& run : inner) {
                    run.link = true;
                    run.href = n.href;
                    if (!run.color.visible()) run.color = ctx.link;
                }
                runs.insert(runs.end(), inner.begin(), inner.end());
                plain += inner_plain;
                break;
            }
            case InlineKind::Image:
                push_run(ctx, runs, plain, base, n.text.empty() ? "image" : n.text, false,
                         colors::transparent, true, n.href, ctx.muted, true);
                break;
            case InlineKind::WikiLink: {
                Inherit st = base;
                const Color c = mix(ctx.link, ctx.heading, 0.45f);
                push_run(ctx, runs, plain, st, n.text, false, colors::transparent, true,
                         "wiki:" + n.href, c);
                break;
            }
            case InlineKind::Embed:
                push_run(ctx, runs, plain, base, "▣ " + (n.text.empty() ? n.href : n.text), false,
                         colors::transparent, true, "wiki:" + n.href, ctx.muted);
                break;
            case InlineKind::Math: {
                Inherit st = base;
                st.italic = true;
                push_run(ctx, runs, plain, st, tex_to_unicode(n.text), false,
                         colors::transparent, false, {}, ctx.heading);
                break;
            }
            case InlineKind::Tag:
                push_run(ctx, runs, plain, base, "\u2009#" + n.text + "\u2009", true, ctx.tag_bg,
                         true, "tag:" + n.text, ctx.muted);
                break;
            case InlineKind::FootnoteRef: {
                const std::string number = n.href.empty() ? "1" : n.href;
                push_run(ctx, runs, plain, base, "[" + number + "]", true,
                         with_alpha(ctx.link, 0.16f), true, "footnote:" + n.text, ctx.link);
                break;
            }
            case InlineKind::Kbd: {
                Inherit st = base;
                st.code = true;
                st.family = ctx.code_family;
                push_run(ctx, runs, plain, st, n.text, true, ctx.code_bg);
                break;
            }
            case InlineKind::Superscript:
                push_run(ctx, runs, plain, base, to_scripts(n.text, true));
                break;
            case InlineKind::Subscript:
                push_run(ctx, runs, plain, base, to_scripts(n.text, false));
                break;
            case InlineKind::SoftBreak:
                push_run(ctx, runs, plain, base, " ");
                break;
            case InlineKind::LineBreak:
                push_run(ctx, runs, plain, base, "\n");
                break;
            case InlineKind::Html:
                break; // presentation tags are handled at parse time
        }
    }
}

} // namespace bamboo::markdown::ui
