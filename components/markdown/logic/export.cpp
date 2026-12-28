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

// Document serializers (Markdown, HTML, plain text) and in-document search.
// Pure functions over the AST, shared by copy-as actions, export UIs and the
// conformance tests.

#include <bamboo/components/markdown/MarkdownApi.hpp>
#include "../syntax/unicode.hpp"

#include <algorithm>
#include <cctype>
#include <sstream>

namespace bamboo::markdown {

namespace {

std::string trim_copy(std::string_view s) {
    while (!s.empty() && (s.front() == ' ' || s.front() == '\t' || s.front() == '\r' || s.front() == '\n')) s.remove_prefix(1);
    while (!s.empty() && (s.back() == ' ' || s.back() == '\t' || s.back() == '\r' || s.back() == '\n')) s.remove_suffix(1);
    return std::string(s);
}

std::string html_escape(std::string_view s) {
    std::string out;
    out.reserve(s.size());
    for (char c : s) {
        switch (c) {
            case '&': out += "&amp;"; break;
            case '<': out += "&lt;"; break;
            case '>': out += "&gt;"; break;
            case '"': out += "&quot;"; break;
            case '\'': out += "&#39;"; break;
            default: out.push_back(c); break;
        }
    }
    return out;
}

std::string fence_for(std::string_view code, char ch) {
    size_t longest = 2;
    size_t run = 0;
    for (char c : code) {
        if (c == ch) {
            ++run;
            longest = std::max(longest, run);
        } else {
            run = 0;
        }
    }
    return std::string(longest + 1, ch);
}

std::string markdown_inline(const std::vector<Inline>& inlines);

std::string wrap_mark(const std::string& body, std::string_view marker) {
    return body.empty() ? std::string() : std::string(marker) + body + std::string(marker);
}

std::string markdown_inline(const std::vector<Inline>& inlines) {
    std::string out;
    for (const Inline& n : inlines) {
        switch (n.kind) {
            case InlineKind::Text: out += n.text; break;
            case InlineKind::Strong: out += wrap_mark(markdown_inline(n.children), "**"); break;
            case InlineKind::Emphasis: out += wrap_mark(markdown_inline(n.children), "*"); break;
            case InlineKind::Strikethrough: out += wrap_mark(markdown_inline(n.children), "~~"); break;
            case InlineKind::Highlight: out += wrap_mark(markdown_inline(n.children), "=="); break;
            case InlineKind::Code: {
                std::string body = n.text;
                size_t max_run = 0;
                for (size_t i = 0; i < body.size();) {
                    if (body[i] != '`') { ++i; continue; }
                    size_t run = 0;
                    while (i + run < body.size() && body[i + run] == '`') ++run;
                    max_run = std::max(max_run, run);
                    i += run;
                }
                const std::string ticks(max_run + 1, '`');
                const bool pad = !body.empty() && (body.front() == '`' || body.back() == '`' ||
                                                   (body.front() == ' ' && body.back() == ' '));
                out += ticks;
                if (pad) out.push_back(' ');
                out += body;
                if (pad) out.push_back(' ');
                out += ticks;
                break;
            }
            case InlineKind::Link:
                out += "[" + markdown_inline(n.children) + "](" + n.href;
                if (!n.title.empty()) out += " \"" + n.title + "\"";
                out += ")";
                break;
            case InlineKind::Image:
                out += "![" + n.text + "](" + n.href;
                if (!n.title.empty()) out += " \"" + n.title + "\"";
                out += ")";
                break;
            case InlineKind::WikiLink: {
                out += "[[" + n.href;
                std::string shown = n.href;
                const size_t hash = shown.find('#');
                if (hash != std::string::npos) {
                    shown = hash == 0 ? shown.substr(1)
                                      : shown.substr(0, hash) + " › " + shown.substr(hash + 1);
                }
                if (!n.text.empty() && n.text != n.href && n.text != shown) {
                    out += "|" + n.text;
                }
                out += "]]";
                break;
            }
            case InlineKind::Embed:
                out += "![[" + n.href + "]]";
                break;
            case InlineKind::Math: out += "$" + n.text + "$"; break;
            case InlineKind::Tag: out += "#" + n.text; break;
            case InlineKind::FootnoteRef: out += "[^" + n.text + "]"; break;
            case InlineKind::Kbd: out += "<kbd>" + n.text + "</kbd>"; break;
            case InlineKind::Html: out += n.text; break;
            case InlineKind::SoftBreak: out += "\n"; break;
            case InlineKind::LineBreak: out += "  \n"; break;
            case InlineKind::Superscript: out += "^" + n.text + "^"; break;
            case InlineKind::Subscript: out += "~" + n.text + "~"; break;
        }
    }
    return out;
}

std::string markdown_blocks(const std::vector<Block>& blocks, int depth = 0);
std::string markdown_block_list_item(const Block& b, int depth);

std::string list_indent(int depth) {
    return std::string(size_t(std::max(0, depth)) * 2, ' ');
}

std::string markdown_block(const Block& b, int depth) {
    const std::string pad = list_indent(depth);
    switch (b.kind) {
        case BlockKind::Paragraph:
            return pad + markdown_inline(b.inlines) + "\n\n";
        case BlockKind::Heading: {
            const int level = std::clamp(b.level, 1, 6);
            std::string attrs;
            if (!b.id.empty() && b.id != slug(plain_text(b.inlines)) && !b.classes.empty()) {
                attrs = " {#" + b.id;
                for (const std::string& c : b.classes) attrs += " ." + c;
                attrs += "}";
            }
            return pad + std::string(size_t(level), '#') + " " + markdown_inline(b.inlines) + attrs + "\n\n";
        }
        case BlockKind::ThematicBreak: return pad + "---\n\n";
        case BlockKind::CodeBlock: {
            const std::string fence = fence_for(b.text, '`');
            return pad + fence + b.info + "\n" + b.text + "\n" + fence + "\n\n";
        }
        case BlockKind::MathBlock: return pad + "$$\n" + b.text + "\n$$\n\n";
        case BlockKind::Quote: {
            std::string inner = markdown_blocks(b.children, depth);
            std::string out;
            std::istringstream in(inner);
            std::string line;
            while (std::getline(in, line)) {
                out += pad + "> " + line + "\n";
            }
            return out + "\n";
        }
        case BlockKind::Callout: {
            std::string head = "> [!" + (b.info.empty() ? std::string("note") : b.info) + "]";
            if (b.fold > 0) head += "+";
            else if (b.fold < 0) head += "-";
            if (!b.text.empty()) head += " " + b.text;
            std::string inner = markdown_blocks(b.children, depth);
            std::string out = pad + head + "\n";
            std::istringstream in(inner);
            std::string line;
            while (std::getline(in, line)) out += pad + "> " + line + "\n";
            return out + "\n";
        }
        case BlockKind::Container: {
            const std::string kind = b.info.empty() ? std::string("note") : b.info;
            std::string out = pad + "::: " + kind;
            if (!b.text.empty()) out += " " + b.text;
            out += "\n" + markdown_blocks(b.children, depth) + pad + ":::\n\n";
            return out;
        }
        case BlockKind::List: {
            std::string out;
            long number = b.start;
            for (const Block& item : b.children) {
                std::string marker = b.ordered ? std::to_string(number++) + (b.marker == ')' ? ")" : ".")
                                               : std::string(1, b.marker ? b.marker : '-');
                if (item.task >= 0) marker += item.task ? " [x]" : " [ ]";
                std::string inner = markdown_blocks(item.children, 0);
                while (inner.size() >= 2 && inner[inner.size() - 2] == '\n' && inner.back() == '\n') {
                    inner.pop_back();
                }
                // First line follows the marker; remaining lines are indented.
                std::istringstream in(inner);
                std::string line;
                bool first = true;
                while (std::getline(in, line)) {
                    if (first) {
                        out += pad + marker + " " + line + "\n";
                        first = false;
                    } else {
                        out += pad + std::string(marker.size() + 1, ' ') + line + "\n";
                    }
                }
                if (first) out += pad + marker + "\n";
                if (!b.tight) out += "\n";
            }
            return out + (b.tight ? "\n" : "");
        }
        case BlockKind::ListItem:
            return markdown_block_list_item(b, depth);
        case BlockKind::Table: {
            std::string out;
            auto row_line = [&](const std::vector<TableCell>& row) {
                std::string line = pad + "|";
                for (size_t i = 0; i < row.size(); ++i) {
                    std::string cell = markdown_inline(row[i].content);
                    for (size_t p = 0; p < cell.size();) {
                        if (cell[p] == '|') {
                            cell.insert(p, "\\");
                            p += 2;
                        } else {
                            ++p;
                        }
                    }
                    line += " " + cell + " |";
                }
                line += "\n";
                return line;
            };
            if (!b.caption.empty()) out += pad + "Table: " + b.caption + "\n";
            if (!b.rows.empty()) out += row_line(b.rows[0]);
            std::string delim = pad + "|";
            for (size_t i = 0; i < b.aligns.size(); ++i) {
                switch (b.aligns[i]) {
                    case Align::Left: delim += " :--- |"; break;
                    case Align::Center: delim += " :---: |"; break;
                    case Align::Right: delim += " ---: |"; break;
                    default: delim += " --- |"; break;
                }
            }
            out += delim + "\n";
            for (size_t r = 1; r < b.rows.size(); ++r) out += row_line(b.rows[r]);
            return out + "\n";
        }
        case BlockKind::Html: return pad + b.text + "\n\n";
        case BlockKind::Details: {
            std::string open = "<details" + std::string(b.fold > 0 ? " open" : "") + ">";
            std::string summary = b.text.empty() ? std::string("Details") : markdown_inline(b.inlines);
            return pad + open + "<summary>" + summary + "</summary>\n\n" +
                   markdown_blocks(b.children, depth) + "</details>\n\n";
        }
        case BlockKind::Definition: {
            std::string out = pad + markdown_inline(b.inlines) + "\n";
            for (const Block& d : b.children) {
                std::string body = markdown_block(d, depth);
                out += pad + ": " + trim_copy(body) + "\n";
            }
            return out + "\n";
        }
        case BlockKind::Toc: return pad + "[TOC]\n\n";
        case BlockKind::Frontmatter:
        case BlockKind::FootnoteDef:
            break;
    }
    return {};
}

std::string markdown_block_list_item(const Block& b, int depth) {
    std::string inner = markdown_blocks(b.children, depth);
    std::string out = inner;
    if (b.task >= 0 && out.empty()) out = b.task ? "[x] " : "[ ] ";
    return out;
}

std::string markdown_blocks(const std::vector<Block>& blocks, int depth) {
    std::string out;
    for (const Block& b : blocks) out += markdown_block(b, depth);
    return out;
}

std::string html_inline(const std::vector<Inline>& inlines);

std::string html_blocks(const std::vector<Block>& blocks);

std::string html_inline(const std::vector<Inline>& inlines) {
    std::string out;
    for (const Inline& n : inlines) {
        switch (n.kind) {
            case InlineKind::Text: out += html_escape(n.text); break;
            case InlineKind::Strong: out += "<strong>" + html_inline(n.children) + "</strong>"; break;
            case InlineKind::Emphasis: out += "<em>" + html_inline(n.children) + "</em>"; break;
            case InlineKind::Strikethrough: out += "<del>" + html_inline(n.children) + "</del>"; break;
            case InlineKind::Highlight: out += "<mark>" + html_inline(n.children) + "</mark>"; break;
            case InlineKind::Code: out += "<code>" + html_escape(n.text) + "</code>"; break;
            case InlineKind::Link: {
                out += "<a href=\"" + html_escape(is_safe_url(n.href) ? n.href : "") + "\"";
                if (!n.title.empty()) out += " title=\"" + html_escape(n.title) + "\"";
                out += ">" + html_inline(n.children) + "</a>";
                break;
            }
            case InlineKind::Image:
                out += "<img src=\"" + html_escape(is_safe_url(n.href) ? n.href : "") + "\" alt=\"" +
                       html_escape(n.text) + "\"";
                if (!n.title.empty()) out += " title=\"" + html_escape(n.title) + "\"";
                out += ">";
                break;
            case InlineKind::WikiLink:
                out += "<a class=\"wikilink\" href=\"" + html_escape("wiki:" + n.href) + "\">" +
                       html_escape(n.text) + "</a>";
                break;
            case InlineKind::Embed:
                out += "<span class=\"embed\">" + html_escape(n.text.empty() ? n.href : n.text) + "</span>";
                break;
            case InlineKind::Math:
                out += "<span class=\"math\">" + html_escape(tex_to_unicode(n.text)) + "</span>";
                break;
            case InlineKind::Tag:
                out += "<span class=\"tag\">#" + html_escape(n.text) + "</span>";
                break;
            case InlineKind::FootnoteRef:
                out += "<sup><a href=\"#fn-" + html_escape(n.text) + "\">[" + html_escape(n.href) + "]</a></sup>";
                break;
            case InlineKind::Kbd: out += "<kbd>" + html_escape(n.text) + "</kbd>"; break;
            case InlineKind::Html: out += html_escape(n.text); break;
            case InlineKind::SoftBreak: out += "\n"; break;
            case InlineKind::LineBreak: out += "<br>\n"; break;
            case InlineKind::Superscript: out += "<sup>" + html_escape(n.text) + "</sup>"; break;
            case InlineKind::Subscript: out += "<sub>" + html_escape(n.text) + "</sub>"; break;
        }
    }
    return out;
}

std::string html_block(const Block& b) {
    switch (b.kind) {
        case BlockKind::Paragraph: return "<p>" + html_inline(b.inlines) + "</p>\n";
        case BlockKind::Heading: {
            const int l = std::clamp(b.level, 1, 6);
            return "<h" + std::to_string(l) + " id=\"" + html_escape(b.id) + "\">" +
                   html_inline(b.inlines) + "</h" + std::to_string(l) + ">\n";
        }
        case BlockKind::ThematicBreak: return "<hr>\n";
        case BlockKind::CodeBlock:
            return "<pre><code class=\"language-" + html_escape(b.info) + "\">" +
                   html_escape(b.text) + "</code></pre>\n";
        case BlockKind::MathBlock:
            return "<div class=\"math math-block\">" + html_escape(tex_to_unicode(b.text)) +
                   "</div>\n";
        case BlockKind::Quote: return "<blockquote>\n" + html_blocks(b.children) + "</blockquote>\n";
        case BlockKind::Callout:
            return "<blockquote class=\"callout callout-" + html_escape(b.info) + "\">\n<p><strong>" +
                   html_escape(b.text.empty() ? (b.info.empty() ? std::string("Note") : b.info) : b.text) + "</strong></p>\n" +
                   html_blocks(b.children) + "</blockquote>\n";
        case BlockKind::Container:
            return "<div class=\"container container-" + html_escape(b.info) + "\">\n" +
                   html_blocks(b.children) + "</div>\n";
        case BlockKind::List: {
            const char* tag = b.ordered ? "ol" : "ul";
            std::string out = std::string("<") + tag;
            if (b.ordered && b.start != 1) out += " start=\"" + std::to_string(b.start) + "\"";
            out += ">\n";
            for (const Block& item : b.children) {
                out += "<li>";
                if (item.task >= 0) {
                    out += "<input type=\"checkbox\" disabled";
                    if (item.task) out += " checked";
                    out += "> ";
                }
                out += html_blocks(item.children) + "</li>\n";
            }
            return out + std::string("</") + tag + ">\n";
        }
        case BlockKind::ListItem: return html_blocks(b.children);
        case BlockKind::Table: {
            std::string out = "<table>\n";
            if (!b.caption.empty()) out += "<caption>" + html_escape(b.caption) + "</caption>\n";
            if (!b.rows.empty()) {
                out += "<thead><tr>";
                for (size_t i = 0; i < b.rows[0].size(); ++i) {
                    std::string align;
                    if (i < b.aligns.size()) {
                        if (b.aligns[i] == Align::Left) align = " style=\"text-align:left\"";
                        else if (b.aligns[i] == Align::Center) align = " style=\"text-align:center\"";
                        else if (b.aligns[i] == Align::Right) align = " style=\"text-align:right\"";
                    }
                    out += "<th" + align + ">" + html_inline(b.rows[0][i].content) + "</th>";
                }
                out += "</tr></thead>\n";
            }
            out += "<tbody>\n";
            for (size_t r = 1; r < b.rows.size(); ++r) {
                out += "<tr>";
                for (size_t i = 0; i < b.rows[r].size(); ++i) {
                    std::string align;
                    if (i < b.aligns.size()) {
                        if (b.aligns[i] == Align::Left) align = " style=\"text-align:left\"";
                        else if (b.aligns[i] == Align::Center) align = " style=\"text-align:center\"";
                        else if (b.aligns[i] == Align::Right) align = " style=\"text-align:right\"";
                    }
                    out += "<td" + align + ">" + html_inline(b.rows[r][i].content) + "</td>";
                }
                out += "</tr>\n";
            }
            return out + "</tbody>\n</table>\n";
        }
        case BlockKind::Html:
            return "<pre class=\"html\">" + html_escape(b.text) + "</pre>\n";
        case BlockKind::Details:
            return "<details" + std::string(b.fold > 0 ? " open" : "") + "><summary>" +
                   (b.text.empty() ? std::string("Details") : html_inline(b.inlines)) +
                   "</summary>\n" + html_blocks(b.children) + "</details>\n";
        case BlockKind::Definition:
            return "<dl><dt>" + html_inline(b.inlines) + "</dt>" + html_blocks(b.children) +
                   "</dl>\n";
        case BlockKind::Toc: return "<nav class=\"toc\"></nav>\n";
        case BlockKind::Frontmatter:
        case BlockKind::FootnoteDef:
            break;
    }
    return {};
}

std::string html_blocks(const std::vector<Block>& blocks) {
    std::string out;
    for (const Block& b : blocks) out += html_block(b);
    return out;
}

} // namespace

std::string to_markdown(const Document& doc) {
    std::string out;
    if (!doc.properties.empty()) {
        out += "---\n";
        for (const auto& [key, value] : doc.properties) out += key + ": " + value + "\n";
        out += "---\n\n";
    }
    out += markdown_blocks(doc.blocks);
    if (!doc.footnotes.empty()) {
        for (const Footnote& fn : doc.footnotes) {
            std::string body = markdown_blocks(fn.blocks);
            while (!body.empty() && body.back() == '\n') body.pop_back();
            out += "[^" + fn.label + "]: " + body + "\n\n";
        }
    }
    if (!doc.references.empty()) {
        for (const auto& [label, value] : doc.references) {
            out += "[" + label + "]: " + value.first;
            if (!value.second.empty()) out += " \"" + value.second + "\"";
            out += "\n";
        }
    }
    while (out.size() >= 2 && out[out.size() - 1] == '\n' && out[out.size() - 2] == '\n') {
        out.pop_back();
    }
    return out;
}

std::string to_html(const Document& doc) {
    std::string out;
    for (const Block& b : doc.blocks) out += html_block(b);
    if (!doc.footnotes.empty()) {
        out += "<section class=\"footnotes\">\n";
        for (const Footnote& fn : doc.footnotes) {
            out += "<div class=\"footnote\" id=\"fn-" + html_escape(fn.label) + "\">";
            out += "<span class=\"footnote-number\">[" + std::to_string(fn.number) + "]</span> ";
            out += html_blocks(fn.blocks);
            out += "</div>\n";
        }
        out += "</section>\n";
    }
    return out;
}

std::string export_document(const Document& doc, OutputFormat format) {
    switch (format) {
        case OutputFormat::Markdown: return to_markdown(doc);
        case OutputFormat::Html: return to_html(doc);
        case OutputFormat::Plain: return doc.plain_text();
    }
    return doc.plain_text();
}

std::vector<SearchMatch> search(const Document& doc, std::string_view query,
                                const SearchOptions& options) {
    std::vector<SearchMatch> matches;
    if (query.empty() || options.max_matches == 0) return matches;
    auto fold_string = [](std::string_view s) {
        using namespace detail;
        std::string out;
        out.reserve(s.size());
        for (size_t i = 0; i < s.size();) {
            const Utf8Char c = decode_utf8(s, i);
            if (!c.valid) {
                out += "\xEF\xBF\xBD";
                i += 1;
                continue;
            }
            const std::string ch = unicode_casefold(s.substr(i, c.len));
            out += ch.empty() ? std::string(s.substr(i, c.len)) : ch;
            i += c.len;
        }
        return out;
    };
    struct Folded {
        std::string folded;
        std::vector<uint32_t> orig_at;
        std::vector<uint8_t> boundary;
    };
    auto fold_with_map = [](std::string_view text, bool case_sensitive) {
        Folded out;
        if (case_sensitive) {
            out.folded.assign(text);
            out.orig_at.resize(text.size() + 1);
            out.boundary.assign(text.size() + 1, 1);
            for (size_t i = 0; i <= text.size(); ++i) out.orig_at[i] = uint32_t(i);
            return out;
        }
        using namespace detail;
        out.boundary.push_back(1);
        out.orig_at.push_back(0);
        for (size_t i = 0; i < text.size();) {
            const Utf8Char c = decode_utf8(text, i);
            if (!c.valid) {
                out.folded += "\xEF\xBF\xBD";
                out.boundary.push_back(0);
                out.orig_at.push_back(0);
                out.boundary.back() = 1;
                out.orig_at.back() = uint32_t(i + 1);
                i += 1;
                continue;
            }
            std::string ch = unicode_casefold(text.substr(i, c.len));
            if (ch.empty()) ch.assign(text.substr(i, c.len));
            for (char b : ch) {
                out.folded.push_back(b);
                out.boundary.push_back(0);
                out.orig_at.push_back(0);
            }
            out.boundary.back() = 1;
            out.orig_at.back() = uint32_t(i + c.len);
            i += c.len;
        }
        return out;
    };
    const std::string needle =
        options.case_sensitive ? std::string(query) : fold_string(query);
    if (needle.empty()) return matches;
    auto is_word_char = [](char c) {
        const unsigned char u = static_cast<unsigned char>(c);
        return std::isalnum(u) != 0 || u >= 0x80;
    };
    auto whole_word_ok = [&](std::string_view original, uint32_t b, uint32_t e) {
        if (!options.whole_word) return true;
        if (b > 0 && is_word_char(original[b - 1])) return false;
        if (e < original.size() && is_word_char(original[e])) return false;
        return true;
    };
    auto scan_text = [&](std::string_view text, SourceRange base, int top_index,
                         std::string_view full_context) {
        if (text.empty() || matches.size() >= options.max_matches) return;
        const Folded folded = fold_with_map(text, options.case_sensitive);
        size_t pos = 0;
        while ((pos = folded.folded.find(needle, pos)) != std::string::npos) {
            const size_t end_f = pos + needle.size();
            if (end_f >= folded.boundary.size() || !folded.boundary[pos] ||
                !folded.boundary[end_f]) {
                pos += 1;
                continue;
            }
            const uint32_t orig_b = folded.orig_at[pos];
            const uint32_t orig_e = folded.orig_at[end_f];
            if (orig_e <= orig_b || orig_e > text.size() ||
                !whole_word_ok(text, orig_b, orig_e)) {
                pos += needle.size();
                continue;
            }
            SearchMatch m;
            m.range = {base.begin + orig_b, base.begin + orig_e};
            m.text = std::string(text.substr(orig_b, orig_e - orig_b));
            m.block_index = top_index;
            if (full_context.empty()) {
                const size_t ctx_b = orig_b > 24 ? orig_b - 24 : 0;
                const size_t ctx_e = std::min(text.size(), size_t(orig_e) + 24);
                m.context = std::string(text.substr(ctx_b, ctx_e - ctx_b));
            } else {
                m.context = std::string(full_context);
            }
            matches.push_back(std::move(m));
            if (matches.size() >= options.max_matches) return;
            pos += needle.size();
        }
    };
    std::function<void(const std::vector<Block>&, int)> scan_blocks =
        [&](const std::vector<Block>& blocks, int top_index) {
            for (const Block& b : blocks) {
                if (matches.size() >= options.max_matches) return;
                SourceRange base = b.range;
                if (b.kind == BlockKind::Paragraph || b.kind == BlockKind::Heading ||
                    b.kind == BlockKind::Callout || b.kind == BlockKind::Details ||
                    b.kind == BlockKind::Definition || b.kind == BlockKind::Container) {
                    if (!b.inlines.empty()) base = b.inlines.front().range;
                    scan_text(plain_text(b.inlines), base, top_index, {});
                } else if (b.kind == BlockKind::CodeBlock || b.kind == BlockKind::MathBlock ||
                           b.kind == BlockKind::Html) {
                    scan_text(b.text, base, top_index, {});
                } else if (b.kind == BlockKind::Table) {
                    for (const auto& row : b.rows) {
                        for (const TableCell& cell : row) {
                            if (matches.size() >= options.max_matches) return;
                            const std::string cell_text = plain_text(cell.content);
                            if (cell_text.empty()) continue;
                            scan_text(cell_text, cell.range, top_index, cell_text);
                        }
                    }
                }
                scan_blocks(b.children, top_index);
            }
        };
    int index = 0;
    for (const Block& b : doc.blocks) {
        if (matches.size() >= options.max_matches) break;
        scan_blocks(std::vector<Block>{b}, index);
        ++index;
    }
    for (const Footnote& fn : doc.footnotes) {
        if (matches.size() >= options.max_matches) break;
        scan_blocks(fn.blocks, -1);
    }
    return matches;
}

} // namespace bamboo::markdown
