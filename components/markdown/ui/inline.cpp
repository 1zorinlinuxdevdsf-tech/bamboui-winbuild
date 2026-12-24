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
// family, which is what makes inline code monospaced.

#include "MarkdownUi.hpp"

#include <bamboo/ui/cursor.hpp>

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

void push_run(const Ctx& ctx, std::vector<TextRun>& runs, std::string& plain, const Inherit& st,
              std::string_view text, bool chip = false, Color chip_color = colors::transparent,
              bool link = false, std::string href = {}, Color color = colors::transparent,
              bool image = false) {
    if (text.empty()) return;
    TextRun run;
    run.text = std::string(text);
    run.weight = st.weight;
    run.weight_num = st.weight_num;
    run.italic = st.italic;
    run.underline = st.underline;
    run.strikethrough = st.strikethrough;
    run.code = st.code;
    run.font_family = st.family;
    const Color chosen = color.visible() ? color : st.color;
    run.color = chosen.visible() ? chosen : colors::transparent;
    run.chip = chip;
    run.chip_color = chip_color;
    run.link = link;
    run.href = std::move(href);
    run.image = image;
    if (run.chip && !run.chip_color.visible()) run.chip_color = ctx.tag_bg;
    runs.push_back(std::move(run));
    plain += text;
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
                Inherit st = base;
                std::string text;
                for (const Inline& c : n.children) {
                    if (c.kind == InlineKind::Text) text += c.text;
                    else if (c.kind == InlineKind::Code) text += c.text;
                }
                if (text.empty()) text = n.text;
                push_run(ctx, runs, plain, st, text, true, ctx.mark_bg);
                break;
            }
            case InlineKind::Code: {
                Inherit st = base;
                st.code = true;
                st.family = ctx.code_family;
                push_run(ctx, runs, plain, st, n.text);
                break;
            }
            case InlineKind::Link: {
                // Children may carry their own emphasis: collect them into
                // their own buffers, then stamp the link onto every run.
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
                         colors::transparent, false, {}, ctx.text.visible() ? ctx.text : ctx.heading);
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
                // Every character of the plain text must also be in a run:
                // selection offsets and the painted glyphs share that string.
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