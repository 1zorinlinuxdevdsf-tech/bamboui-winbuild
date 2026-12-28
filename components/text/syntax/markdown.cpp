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

// The text component's inline markdown is a thin adapter over the markdown
// component's shared inline parser (components/markdown/syntax/inline.cpp),
// keeping one implementation for emphasis, links, entities and autolinks.
// References and definitions are collected here, then the Inline tree is
// flattened back into TextRuns with the legacy style mapping.

#include <bamboo/components/text/TextMarkdown.hpp>

#include "../../markdown/syntax/syntax_internal.hpp"

#include <algorithm>
#include <cstdint>
#include <map>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace bamboo::txt::markdown {

namespace {

using Runs = std::vector<TextRun>;

bool same_style(const TextRun& a, const TextRun& b) {
    return a.weight == b.weight && a.weight_num == b.weight_num && a.italic == b.italic &&
           a.underline == b.underline && a.strikethrough == b.strikethrough &&
           a.code == b.code && a.link == b.link && a.image == b.image &&
           a.color.r == b.color.r && a.color.g == b.color.g && a.color.b == b.color.b &&
           a.color.a == b.color.a && a.href == b.href && a.font_family == b.font_family;
}

void append_run(Runs& out, std::string_view text, const TextRun& style) {
    if (text.empty()) return;
    if (!out.empty() && same_style(out.back(), style)) {
        out.back().text.append(text);
        return;
    }
    TextRun run = style;
    run.text.assign(text);
    out.push_back(std::move(run));
}

bool is_space_char(char c) {
    return c == ' ' || c == '\t' || c == '\r' || c == '\n';
}

std::string_view trim_view(std::string_view value) {
    while (!value.empty() && is_space_char(value.front())) value.remove_prefix(1);
    while (!value.empty() && is_space_char(value.back())) value.remove_suffix(1);
    return value;
}

std::map<std::string, std::pair<std::string, std::string>, std::less<>>
collect_references(std::string_view source, std::string& cleaned) {
    using namespace bamboo::markdown;
    std::map<std::string, std::pair<std::string, std::string>, std::less<>> references;
    cleaned.clear();
    cleaned.reserve(source.size());

    size_t pos = 0;
    while (pos <= source.size()) {
        const size_t end = source.find('\n', pos);
        const size_t line_end = end == std::string_view::npos ? source.size() : end;
        const std::string_view line = source.substr(pos, line_end - pos);

        bool definition = false;
        size_t k = 0;
        while (k < line.size() && k < 3 && line[k] == ' ') ++k;
        if (k < line.size() && line[k] == '[' && !(k + 1 < line.size() && line[k + 1] == '^')) {
            const size_t close = line.find("]:", k + 1);
            if (close != std::string_view::npos && close > k + 1) {
                const std::string_view id = trim_view(line.substr(k + 1, close - k - 1));
                std::string_view rest = trim_view(line.substr(close + 2));
                std::string_view dest = rest;
                std::string title;
                if (!dest.empty() && dest.front() == '<') {
                    const size_t gt = dest.find('>');
                    if (gt != std::string_view::npos) {
                        dest = dest.substr(1, gt - 1);
                        rest = trim_view(rest.substr(gt + 1));
                    }
                } else {
                    const size_t space = dest.find_first_of(" \t");
                    if (space != std::string_view::npos) {
                        dest = dest.substr(0, space);
                        rest = trim_view(rest.substr(space));
                    } else {
                        rest = {};
                    }
                }
                if (!rest.empty() && rest.size() >= 2 &&
                    ((rest.front() == '"' && rest.back() == '"') ||
                     (rest.front() == '\'' && rest.back() == '\'') ||
                     (rest.front() == '(' && rest.back() == ')'))) {
                    title = std::string(rest.substr(1, rest.size() - 2));
                }
                const std::string key =
                    bamboo::markdown::detail::normalize_label(id);
                if (!id.empty() && !dest.empty()) {
                    references.try_emplace(key, std::string(dest), title);
                    definition = true;
                }
            }
        }

        if (!definition) {
            cleaned.append(line);
            if (line_end < source.size()) cleaned.push_back('\n');
        }
        if (line_end >= source.size()) break;
        pos = line_end + 1;
    }
    return references;
}

struct Style {
    FontWeight weight = FontWeight::Regular;
    float weight_num = 0.0f;
    bool italic = false;
    bool underline = false;
    bool strikethrough = false;
    bool code = false;
    bool link = false;
    bool image = false;
    std::string href{};
};

void emit_style(Runs& out, std::string_view text, const Style& style) {
    TextRun run;
    run.weight = style.weight;
    run.weight_num = style.weight_num;
    run.italic = style.italic;
    run.underline = style.underline;
    run.strikethrough = style.strikethrough;
    run.code = style.code;
    run.link = style.link;
    run.image = style.image;
    run.href = style.href;
    append_run(out, text, run);
}

void flatten(const std::vector<bamboo::markdown::Inline>& inlines, const Style& style, Runs& out) {
    using namespace bamboo::markdown;
    for (const Inline& n : inlines) {
        switch (n.kind) {
            case InlineKind::Text:
                emit_style(out, n.text, style);
                break;
            case InlineKind::Strong: {
                Style inner = style;
                inner.weight = FontWeight::Bold;
                inner.weight_num = 0.0f;
                flatten(n.children, inner, out);
                break;
            }
            case InlineKind::Emphasis: {
                Style inner = style;
                inner.italic = true;
                flatten(n.children, inner, out);
                break;
            }
            case InlineKind::Strikethrough: {
                Style inner = style;
                inner.strikethrough = true;
                flatten(n.children, inner, out);
                break;
            }
            case InlineKind::Highlight: {
                Style inner = style;
                flatten(n.children, inner, out);
                break;
            }
            case InlineKind::Code: {
                Style inner = style;
                inner.code = true;
                emit_style(out, n.text, inner);
                break;
            }
            case InlineKind::Link: {
                Style inner = style;
                inner.link = true;
                inner.underline = true;
                inner.href = n.href;
                flatten(n.children, inner, out);
                break;
            }
            case InlineKind::Image: {
                Style inner = style;
                inner.image = true;
                inner.italic = true;
                inner.href = n.href;
                emit_style(out, n.text, inner);
                break;
            }
            case InlineKind::WikiLink:
                emit_style(out, n.text, style);
                break;
            case InlineKind::Embed:
                emit_style(out, n.href, style);
                break;
            case InlineKind::Math:
                emit_style(out, n.text, style);
                break;
            case InlineKind::Tag:
                emit_style(out, "#" + n.text, style);
                break;
            case InlineKind::FootnoteRef:
                emit_style(out, "[" + n.href + "]", style);
                break;
            case InlineKind::Kbd:
                emit_style(out, n.text, style);
                break;
            case InlineKind::Html:
                emit_style(out, n.text, style);
                break;
            case InlineKind::SoftBreak:
            case InlineKind::LineBreak:
                emit_style(out, "\n", style);
                break;
            case InlineKind::Superscript:
            case InlineKind::Subscript:
                emit_style(out, n.text, style);
                break;
        }
    }
}

} // namespace

std::vector<TextRun> parse(std::string_view value, FontWeight base_weight,
                           float base_weight_num) {
    using namespace bamboo::markdown;
    std::string cleaned;
    auto references = collect_references(value, cleaned);

    Options options;
    options.gfm = true;
    options.obsidian = false;
    options.math = false;
    options.emoji = false;
    options.html = false;
    options.frontmatter = false;
    options.inline_footnotes = false;
    options.email_autolinks = false;
    options.containers = false;
    options.definitions = false;
    options.block_ids = false;
    options.heading_attributes = false;
    options.smart_punctuation = false;

    std::vector<std::string> order;
    size_t budget = options.max_inlines;
    bamboo::markdown::detail::InlineContext cx;
    cx.options = &options;
    cx.references = &references;
    cx.footnote_order = &order;
    cx.inline_budget = &budget;

    Style style;
    style.weight = base_weight;
    style.weight_num = base_weight_num;
    Runs out;
    flatten(bamboo::markdown::detail::parse_inlines(cleaned, 0, cx), style, out);
    return out;
}

} // namespace bamboo::txt::markdown
