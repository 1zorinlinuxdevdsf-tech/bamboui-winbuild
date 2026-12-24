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

// Block phase: source lines -> Block tree, then the inline phase over every
// paragraph, heading, cell and title. Containers (quotes, callouts, list
// items, footnotes, details) collect their lines, strip their prefix and
// parse the result recursively, which keeps each construct in one place.

#include "syntax_internal.hpp"

#include <bamboo/components/markdown/MarkdownApi.hpp>

#include <algorithm>
#include <set>

namespace bamboo::markdown {

namespace {

using namespace detail;

struct Line {
    std::string text;
    uint32_t offset = 0; // source offset of text[0]
};

using Lines = std::vector<Line>;

struct BlockCx {
    const Options& opt;
    Document& doc;
    std::set<std::string, std::less<>> footnote_labels;
};

bool blank(const Line& l) {
    for (char c : l.text) {
        if (!is_space(c)) return false;
    }
    return true;
}

int indent_of(const Line& l) {
    int n = 0;
    for (char c : l.text) {
        if (c != ' ') break;
        ++n;
    }
    return n;
}

Line strip(const Line& l, int n) {
    int k = 0;
    while (k < n && k < int(l.text.size()) && l.text[size_t(k)] == ' ') ++k;
    return Line{l.text.substr(size_t(k)), l.offset + uint32_t(k)};
}

Line strip_chars(const Line& l, size_t n) {
    n = std::min(n, l.text.size());
    return Line{l.text.substr(n), l.offset + uint32_t(n)};
}

Lines split_lines(std::string_view s, uint32_t base) {
    Lines out;
    size_t i = 0;
    while (i <= s.size()) {
        size_t e = s.find('\n', i);
        if (e == std::string_view::npos) e = s.size();
        std::string_view raw = s.substr(i, e - i);
        if (!raw.empty() && raw.back() == '\r') raw.remove_suffix(1);
        Line l;
        l.offset = base + uint32_t(i);
        // Leading tabs become spaces (tab stop 4); the rest stays as written.
        size_t k = 0;
        int col = 0;
        while (k < raw.size() && (raw[k] == ' ' || raw[k] == '\t')) {
            const int w = raw[k] == '\t' ? 4 - (col % 4) : 1;
            l.text.append(size_t(w), ' ');
            col += w;
            ++k;
        }
        l.text.append(raw.substr(k));
        out.push_back(std::move(l));
        if (e == s.size()) break;
        i = e + 1;
    }
    return out;
}

// ── Line classifiers ────────────────────────────────────────────────────────

struct Fence {
    char ch = 0;
    int len = 0;
    std::string info;
};

bool fence_open(std::string_view t, Fence& f) {
    if (t.empty() || (t[0] != '`' && t[0] != '~')) return false;
    int n = 0;
    while (n < int(t.size()) && t[size_t(n)] == t[0]) ++n;
    if (n < 3) return false;
    const std::string_view info = trim(t.substr(size_t(n)));
    if (t[0] == '`' && info.find('`') != std::string_view::npos) return false;
    f.ch = t[0];
    f.len = n;
    f.info = std::string(info);
    return true;
}

bool fence_close(std::string_view t, const Fence& f) {
    int n = 0;
    while (n < int(t.size()) && t[size_t(n)] == f.ch) ++n;
    return n >= f.len && trim(t.substr(size_t(n))).empty();
}

int atx_level(std::string_view t) {
    int n = 0;
    while (n < int(t.size()) && t[size_t(n)] == '#') ++n;
    if (n < 1 || n > 6) return 0;
    if (size_t(n) < t.size() && t[size_t(n)] != ' ' && t[size_t(n)] != '\t') return 0;
    return n;
}

bool thematic_break(std::string_view t) {
    if (t.empty()) return false;
    const char c = t[0];
    if (c != '*' && c != '-' && c != '_') return false;
    int n = 0;
    for (char ch : t) {
        if (ch == c) ++n;
        else if (ch != ' ' && ch != '\t') return false;
    }
    return n >= 3;
}

struct Marker {
    bool ordered = false;
    char ch = 0;     // bullet char or ordered delimiter
    int number = 1;
    int width = 0;   // marker length
    bool empty = false; // nothing after the marker
};

bool list_marker(std::string_view t, Marker& m) {
    if (t.empty()) return false;
    if (t[0] == '-' || t[0] == '+' || t[0] == '*') {
        if (t.size() > 1 && t[1] != ' ' && t[1] != '\t') return false;
        m = Marker{false, t[0], 1, 1, trim(t.substr(1)).empty()};
        return true;
    }
    size_t n = 0;
    int number = 0;
    while (n < t.size() && n < 9 && t[n] >= '0' && t[n] <= '9') {
        number = number * 10 + (t[n] - '0');
        ++n;
    }
    if (n == 0 || n >= t.size() || (t[n] != '.' && t[n] != ')')) return false;
    if (n + 1 < t.size() && t[n + 1] != ' ' && t[n + 1] != '\t') return false;
    m = Marker{true, t[n], number, int(n) + 1, trim(t.substr(n + 1)).empty()};
    return true;
}

std::vector<std::string_view> split_row(std::string_view t) {
    t = trim(t);
    if (!t.empty() && t.front() == '|') t.remove_prefix(1);
    if (!t.empty() && t.back() == '|' && (t.size() < 2 || t[t.size() - 2] != '\\')) t.remove_suffix(1);
    std::vector<std::string_view> cells;
    size_t b = 0;
    bool in_code = false;
    for (size_t i = 0; i < t.size(); ++i) {
        if (t[i] == '\\') {
            ++i;
            continue;
        }
        if (t[i] == '`') in_code = !in_code;
        if (t[i] == '|' && !in_code) {
            cells.push_back(trim(t.substr(b, i - b)));
            b = i + 1;
        }
    }
    cells.push_back(trim(t.substr(b)));
    return cells;
}

bool delimiter_row(std::string_view t, std::vector<Align>& aligns) {
    t = trim(t);
    if (t.find('-') == std::string_view::npos) return false;
    if (t.find('|') == std::string_view::npos && t.find(':') == std::string_view::npos) {
        // "---" alone is a thematic break / setext underline, not a table.
        return false;
    }
    aligns.clear();
    for (std::string_view c : split_row(t)) {
        if (c.empty()) return false;
        const bool left = c.front() == ':', right = c.back() == ':';
        std::string_view dashes = c;
        if (left) dashes.remove_prefix(1);
        if (right && !dashes.empty()) dashes.remove_suffix(1);
        if (dashes.empty()) return false;
        for (char ch : dashes) {
            if (ch != '-') return false;
        }
        aligns.push_back(left && right ? Align::Center : right ? Align::Right : left ? Align::Left : Align::None);
    }
    return !aligns.empty();
}

bool html_block_start(std::string_view t) {
    if (t.size() < 2 || t[0] != '<') return false;
    if (starts_with(t, "<!--")) return true;
    static constexpr std::string_view kTags[] = {
        "address", "article", "aside", "blockquote", "center", "dd", "details", "div", "dl",
        "dt", "figcaption", "figure", "footer", "form", "h1", "h2", "h3", "h4", "h5", "h6",
        "header", "hr", "iframe", "img", "li", "main", "nav", "ol", "p", "picture", "pre",
        "section", "source", "summary", "table", "tbody", "td", "th", "thead", "tr", "ul",
        "video", "audio", "br", "a", "script", "style"};
    size_t i = 1;
    if (t[i] == '/') ++i;
    size_t e = i;
    while (e < t.size() && (is_alnum(t[e]))) ++e;
    if (e == i) return false;
    const char after = e < t.size() ? t[e] : '\0';
    if (after != '\0' && after != ' ' && after != '>' && after != '/' && after != '\t') return false;
    std::string name;
    for (size_t k = i; k < e; ++k) name.push_back(lower(t[k]));
    for (std::string_view tag : kTags) {
        if (name == tag) return true;
    }
    return false;
}

bool footnote_def(std::string_view t, std::string& label, size_t& content) {
    if (!starts_with(t, "[^")) return false;
    const size_t close = t.find("]:");
    if (close == std::string_view::npos || close < 3) return false;
    const std::string_view l = t.substr(2, close - 2);
    for (char c : l) {
        if (is_space(c)) return false;
    }
    label = normalize_label(l);
    content = close + 2;
    return true;
}

bool callout_head(std::string_view t, std::string& type, int& fold, std::string& title) {
    if (!starts_with(t, "[!")) return false;
    const size_t close = t.find(']');
    if (close == std::string_view::npos || close < 3) return false;
    type.clear();
    for (char c : t.substr(2, close - 2)) {
        if (!is_alnum(c) && c != '-' && c != '_') return false;
        type.push_back(lower(c));
    }
    std::string_view rest = t.substr(close + 1);
    fold = 0;
    if (!rest.empty() && (rest[0] == '+' || rest[0] == '-')) {
        fold = rest[0] == '+' ? 1 : -1;
        rest.remove_prefix(1);
    }
    title = std::string(trim(rest));
    return true;
}

class BlockParser {
public:
    BlockParser(BlockCx& cx) : m_cx(cx), m_opt(cx.opt) {}

    // Does this line start a block that interrupts a paragraph?
    bool interrupts(const Line& l) const {
        if (blank(l)) return true;
        if (indent_of(l) >= 4) return false;
        const std::string_view t = std::string_view(l.text).substr(size_t(indent_of(l)));
        Fence f;
        Marker m;
        std::string label;
        size_t content = 0;
        if (atx_level(t) || thematic_break(t) || fence_open(t, f) || t[0] == '>') return true;
        if (m_opt.math && starts_with(t, "$$")) return true;
        if (m_opt.html && html_block_start(t) && !starts_with_ci(t, "<a") && !starts_with_ci(t, "<img") &&
            !starts_with_ci(t, "<br")) {
            return true;
        }
        if (list_marker(t, m) && !m.empty && (!m.ordered || m.number == 1)) return true;
        if (m_opt.gfm && footnote_def(t, label, content)) return true;
        return false;
    }

    std::vector<Block> parse(const Lines& lines, int depth) {
        std::vector<Block> out;
        size_t k = 0;
        while (k < lines.size()) {
            const Line& line = lines[k];
            if (blank(line)) {
                ++k;
                continue;
            }
            const int ind = indent_of(line);
            const std::string_view t = std::string_view(line.text).substr(size_t(std::min(ind, 3)));

            if (depth == 0 && k == 0 && m_opt.frontmatter && trim(line.text) == "---" &&
                line.offset == 0 && frontmatter(lines, k, out)) {
                continue;
            }
            if (ind >= 4) {
                indented_code(lines, k, out);
                continue;
            }
            Fence fence;
            if (fence_open(t, fence)) {
                fenced_code(lines, k, ind, fence, out);
                continue;
            }
            if (m_opt.math && starts_with(t, "$$")) {
                math_block(lines, k, out);
                continue;
            }
            if (const int level = atx_level(t)) {
                heading(line, t, level, out);
                ++k;
                continue;
            }
            if (thematic_break(t)) {
                Block b;
                b.kind = BlockKind::ThematicBreak;
                b.range = {line.offset, line.offset + uint32_t(line.text.size())};
                out.push_back(std::move(b));
                ++k;
                continue;
            }
            if (m_opt.obsidian && starts_with(t, "%%")) {
                comment(lines, k);
                continue;
            }
            if (t[0] == '>' && depth < m_opt.max_depth) {
                quote(lines, k, depth, out);
                continue;
            }
            if (m_opt.html && starts_with_ci(t, "<details")) {
                if (details(lines, k, depth, out)) continue;
            }
            if (m_opt.html && html_block_start(t)) {
                html(lines, k, out);
                continue;
            }
            std::string label;
            size_t content = 0;
            if (m_opt.gfm && footnote_def(t, label, content)) {
                footnote(lines, k, depth, label, content);
                continue;
            }
            std::vector<Align> aligns;
            if (m_opt.gfm && t.find('|') != std::string_view::npos && k + 1 < lines.size() &&
                indent_of(lines[k + 1]) < 4 && delimiter_row(lines[k + 1].text, aligns) &&
                split_row(t).size() == aligns.size()) {
                table(lines, k, aligns, out);
                continue;
            }
            Marker marker;
            if (list_marker(t, marker) && depth < m_opt.max_depth) {
                list(lines, k, depth, out);
                continue;
            }
            paragraph(lines, k, out);
        }
        return out;
    }

private:
    BlockCx& m_cx;
    const Options& m_opt;

    static SourceRange span(const Lines& lines, size_t b, size_t e) {
        if (b >= e) return {};
        return {lines[b].offset, lines[e - 1].offset + uint32_t(lines[e - 1].text.size())};
    }

    bool frontmatter(const Lines& lines, size_t& k, std::vector<Block>& out) {
        size_t m = k + 1;
        while (m < lines.size() && trim(lines[m].text) != "---" && trim(lines[m].text) != "...") ++m;
        if (m >= lines.size()) return false;
        Block b;
        b.kind = BlockKind::Frontmatter;
        b.range = span(lines, k, m + 1);
        std::string last_key;
        for (size_t i = k + 1; i < m; ++i) {
            b.text += lines[i].text;
            b.text.push_back('\n');
            const std::string_view t = lines[i].text;
            const std::string_view tt = trim(t);
            if (tt.empty() || tt[0] == '#') continue;
            if (starts_with(tt, "- ") && !last_key.empty() && !m_cx.doc.properties.empty()) {
                std::string& v = m_cx.doc.properties.back().second;
                if (!v.empty()) v += ", ";
                v += std::string(trim(tt.substr(2)));
                continue;
            }
            const size_t colon = t.find(':');
            if (colon == std::string_view::npos || indent_of(lines[i]) > 0) continue;
            last_key = std::string(trim(t.substr(0, colon)));
            std::string value(trim(t.substr(colon + 1)));
            if (value.size() >= 2 && value.front() == '[' && value.back() == ']') {
                value = value.substr(1, value.size() - 2);
            }
            if (value.size() >= 2 && (value.front() == '"' || value.front() == '\'') && value.back() == value.front()) {
                value = value.substr(1, value.size() - 2);
            }
            m_cx.doc.properties.emplace_back(last_key, value);
        }
        if (!b.text.empty()) b.text.pop_back();
        out.push_back(std::move(b));
        k = m + 1;
        return true;
    }

    void indented_code(const Lines& lines, size_t& k, std::vector<Block>& out) {
        size_t m = k;
        size_t last = k;
        while (m < lines.size() && (blank(lines[m]) || indent_of(lines[m]) >= 4)) {
            if (!blank(lines[m])) last = m;
            ++m;
        }
        Block b;
        b.kind = BlockKind::CodeBlock;
        b.range = span(lines, k, last + 1);
        for (size_t i = k; i <= last; ++i) {
            b.text += strip(lines[i], 4).text;
            if (i != last) b.text.push_back('\n');
        }
        out.push_back(std::move(b));
        k = last + 1;
    }

    void fenced_code(const Lines& lines, size_t& k, int ind, const Fence& fence, std::vector<Block>& out) {
        size_t m = k + 1;
        Block b;
        b.kind = BlockKind::CodeBlock;
        const size_t sp = fence.info.find_first_of(" \t{");
        b.info = unescape(fence.info.substr(0, sp));
        bool closed = false;
        while (m < lines.size()) {
            const Line& l = lines[m];
            if (indent_of(l) < 4 && fence_close(std::string_view(l.text).substr(size_t(indent_of(l))), fence)) {
                closed = true;
                break;
            }
            if (m > k + 1) b.text.push_back('\n');
            b.text += strip(l, ind).text;
            ++m;
        }
        b.range = span(lines, k, closed ? m + 1 : m);
        out.push_back(std::move(b));
        k = closed ? m + 1 : m;
    }

    void math_block(const Lines& lines, size_t& k, std::vector<Block>& out) {
        Block b;
        b.kind = BlockKind::MathBlock;
        std::string_view first = trim(lines[k].text);
        first.remove_prefix(2);
        const size_t close = first.find("$$");
        if (close != std::string_view::npos) {
            b.text = std::string(trim(first.substr(0, close)));
            b.range = span(lines, k, k + 1);
            out.push_back(std::move(b));
            ++k;
            return;
        }
        std::string body(trim(first));
        size_t m = k + 1;
        for (; m < lines.size(); ++m) {
            const std::string_view t = trim(lines[m].text);
            const size_t end = t.find("$$");
            if (end != std::string_view::npos) {
                if (!body.empty() && end > 0) body.push_back('\n');
                body += std::string(trim(t.substr(0, end)));
                break;
            }
            if (!body.empty()) body.push_back('\n');
            body += std::string(t);
        }
        b.text = body;
        b.range = span(lines, k, std::min(m + 1, lines.size()));
        out.push_back(std::move(b));
        k = std::min(m + 1, lines.size());
    }

    void heading(const Line& line, std::string_view t, int level, std::vector<Block>& out) {
        std::string_view body = trim(t.substr(size_t(level)));
        // Closing sequence: " ##" at the end.
        size_t e = body.size();
        while (e > 0 && body[e - 1] == '#') --e;
        if (e == 0 || body[e - 1] == ' ') body = trim(body.substr(0, e));
        Block b;
        b.kind = BlockKind::Heading;
        b.level = level;
        b.text = std::string(body);
        b.range = {line.offset, line.offset + uint32_t(line.text.size())};
        out.push_back(std::move(b));
    }

    void comment(const Lines& lines, size_t& k) {
        const std::string_view t = trim(lines[k].text);
        if (t.size() >= 4 && t.substr(t.size() - 2) == "%%") {
            ++k;
            return;
        }
        size_t m = k + 1;
        while (m < lines.size() && lines[m].text.find("%%") == std::string::npos) ++m;
        k = std::min(m + 1, lines.size());
    }

    void quote(const Lines& lines, size_t& k, int depth, std::vector<Block>& out) {
        Lines inner;
        const size_t start = k;
        bool last_para = false;
        while (k < lines.size()) {
            const Line& l = lines[k];
            const int ind = indent_of(l);
            const std::string_view t = std::string_view(l.text).substr(size_t(std::min(ind, 3)));
            if (ind < 4 && !t.empty() && t[0] == '>') {
                Line s = strip_chars(l, size_t(std::min(ind, 3)) + 1);
                if (!s.text.empty() && s.text[0] == ' ') s = strip_chars(s, 1);
                last_para = !blank(s);
                inner.push_back(std::move(s));
                ++k;
                continue;
            }
            // Lazy continuation of a paragraph inside the quote.
            if (last_para && !blank(l) && !interrupts(l)) {
                inner.push_back(strip(l, ind));
                ++k;
                continue;
            }
            break;
        }
        Block b;
        b.range = span(lines, start, k);
        std::string type, title;
        int fold = 0;
        if (!inner.empty() && callout_head(inner[0].text, type, fold, title) && (m_opt.obsidian || m_opt.gfm)) {
            b.kind = BlockKind::Callout;
            b.info = type;
            b.fold = fold;
            b.text = title;
            const uint32_t title_off = inner[0].offset + uint32_t(inner[0].text.size() - title.size());
            b.level = int(title_off); // used for the title's inline offset, then reset
            inner.erase(inner.begin());
        } else {
            b.kind = BlockKind::Quote;
        }
        b.children = parse(inner, depth + 1);
        out.push_back(std::move(b));
    }

    bool details(const Lines& lines, size_t& k, int depth, std::vector<Block>& out) {
        size_t m = k;
        while (m < lines.size() && lines[m].text.find("</details>") == std::string::npos) ++m;
        if (m >= lines.size()) return false;
        std::string all;
        for (size_t i = k; i <= m; ++i) {
            all += lines[i].text;
            all.push_back('\n');
        }
        Block b;
        b.kind = BlockKind::Details;
        b.range = span(lines, k, m + 1);
        const size_t open_end = all.find('>');
        b.fold = all.substr(0, open_end).find("open") != std::string::npos ? 1 : -1;
        const size_t sb = all.find("<summary>");
        const size_t se = all.find("</summary>");
        size_t body_from_line = k + 1;
        if (sb != std::string::npos && se != std::string::npos && se > sb) {
            b.text = std::string(trim(std::string_view(all).substr(sb + 9, se - sb - 9)));
            // Body starts on the line after the one holding </summary>.
            size_t acc = 0;
            for (size_t i = k; i <= m; ++i) {
                acc += lines[i].text.size() + 1;
                if (acc > se) {
                    body_from_line = i + 1;
                    break;
                }
            }
        } else {
            b.text = "Details";
        }
        Lines inner;
        for (size_t i = body_from_line; i < m; ++i) inner.push_back(lines[i]);
        // Text before </details> on its own line.
        const size_t close = lines[m].text.find("</details>");
        if (m >= body_from_line && close > 0) {
            Line tail = lines[m];
            tail.text = tail.text.substr(0, close);
            inner.push_back(std::move(tail));
        }
        b.level = int(lines[k].offset);
        b.children = parse(inner, depth + 1);
        out.push_back(std::move(b));
        k = m + 1;
        return true;
    }

    void html(const Lines& lines, size_t& k, std::vector<Block>& out) {
        const bool comment = starts_with(trim(lines[k].text), "<!--");
        size_t m = k;
        std::string text;
        while (m < lines.size()) {
            if (!comment && blank(lines[m])) break;
            if (m > k) text.push_back('\n');
            text += lines[m].text;
            ++m;
            if (comment && text.find("-->") != std::string::npos) break;
        }
        Block b;
        b.kind = BlockKind::Html;
        b.text = std::move(text);
        b.range = span(lines, k, m);
        out.push_back(std::move(b));
        k = m;
    }

    void footnote(const Lines& lines, size_t& k, int depth, const std::string& label, size_t content) {
        const int ind = indent_of(lines[k]);
        Lines inner;
        Line first = strip_chars(lines[k], size_t(ind) + content);
        if (!first.text.empty() && first.text[0] == ' ') first = strip_chars(first, 1);
        inner.push_back(std::move(first));
        size_t m = k + 1;
        bool prev_blank = false;
        while (m < lines.size()) {
            const Line& l = lines[m];
            if (blank(l)) {
                inner.push_back(Line{"", l.offset});
                prev_blank = true;
                ++m;
                continue;
            }
            if (indent_of(l) >= 2) {
                inner.push_back(strip(l, 4));
                prev_blank = false;
                ++m;
                continue;
            }
            if (!prev_blank && !interrupts(l)) {
                inner.push_back(l);
                ++m;
                continue;
            }
            break;
        }
        while (!inner.empty() && blank(inner.back())) inner.pop_back();
        Footnote fn;
        fn.label = label;
        fn.blocks = parse(inner, depth + 1);
        m_cx.footnote_labels.insert(label);
        m_cx.doc.footnotes.push_back(std::move(fn));
        k = m;
    }

    void table(const Lines& lines, size_t& k, const std::vector<Align>& aligns, std::vector<Block>& out) {
        Block b;
        b.kind = BlockKind::Table;
        b.aligns = aligns;
        auto row = [&](const Line& l) {
            std::vector<TableCell> cells;
            for (std::string_view c : split_row(l.text)) {
                TableCell cell;
                Inline raw;
                // Escaped pipes are literal inside cells.
                std::string text;
                for (size_t i = 0; i < c.size(); ++i) {
                    if (c[i] == '\\' && i + 1 < c.size() && c[i + 1] == '|') continue;
                    text.push_back(c[i]);
                }
                raw.text = std::move(text);
                const size_t at = std::string_view(l.text).find(c);
                cell.range.begin = l.offset + uint32_t(at == std::string_view::npos ? 0 : at);
                cell.range.end = cell.range.begin + uint32_t(c.size());
                cell.content.push_back(std::move(raw));
                cells.push_back(std::move(cell));
            }
            cells.resize(aligns.size());
            return cells;
        };
        const size_t start = k;
        b.rows.push_back(row(lines[k]));
        k += 2;
        while (k < lines.size() && !blank(lines[k])) {
            const Line& l = lines[k];
            const std::string_view t = std::string_view(l.text).substr(size_t(std::min(indent_of(l), 3)));
            Fence f;
            if (indent_of(l) < 4 && (t[0] == '>' || atx_level(t) || fence_open(t, f) || thematic_break(t))) break;
            b.rows.push_back(row(l));
            ++k;
        }
        b.range = span(lines, start, k);
        out.push_back(std::move(b));
    }

    void list(const Lines& lines, size_t& k, int depth, std::vector<Block>& out) {
        Block list;
        list.kind = BlockKind::List;
        const size_t start = k;
        Marker first;
        {
            const int ind = indent_of(lines[k]);
            list_marker(std::string_view(lines[k].text).substr(size_t(ind)), first);
        }
        list.ordered = first.ordered;
        list.start = first.number;
        list.marker = first.ch;
        bool blank_between = false;

        while (k < lines.size()) {
            const Line& l = lines[k];
            const int ind = indent_of(l);
            if (ind >= 4) break;
            const std::string_view t = std::string_view(l.text).substr(size_t(ind));
            Marker m;
            if (!list_marker(t, m) || m.ordered != first.ordered || m.ch != first.ch) break;
            if (thematic_break(t)) break;

            // Content column: marker plus 1..4 spaces (5+ means indented code: use 1).
            int sp = 0;
            while (size_t(m.width + sp) < t.size() && t[size_t(m.width + sp)] == ' ') ++sp;
            if (m.empty) sp = 1;
            else if (sp > 4) sp = 1;
            const int content_indent = ind + m.width + sp;

            Block item;
            item.kind = BlockKind::ListItem;
            Lines inner;
            Line firstl = strip_chars(l, size_t(std::min<int>(content_indent, int(l.text.size()))));
            if (m_opt.gfm && firstl.text.size() >= 3 && firstl.text[0] == '[' && firstl.text[2] == ']' &&
                (firstl.text[1] == ' ' || firstl.text[1] == 'x' || firstl.text[1] == 'X') &&
                (firstl.text.size() == 3 || firstl.text[3] == ' ')) {
                item.task = firstl.text[1] == ' ' ? 0 : 1;
                item.task_offset = firstl.offset + 1;
                firstl = strip_chars(firstl, firstl.text.size() > 3 ? 4 : 3);
            }
            inner.push_back(std::move(firstl));
            size_t m2 = k + 1;
            bool prev_blank = false;
            bool inner_blank = false;
            while (m2 < lines.size()) {
                const Line& n = lines[m2];
                if (blank(n)) {
                    inner.push_back(Line{"", n.offset});
                    prev_blank = true;
                    ++m2;
                    continue;
                }
                const int nind = indent_of(n);
                if (nind >= content_indent) {
                    if (prev_blank) inner_blank = true;
                    inner.push_back(strip(n, content_indent));
                    prev_blank = false;
                    ++m2;
                    continue;
                }
                if (!prev_blank && !interrupts(n)) {
                    Marker nm;
                    if (!list_marker(std::string_view(n.text).substr(size_t(nind)), nm)) {
                        inner.push_back(strip(n, nind));
                        ++m2;
                        continue;
                    }
                }
                break;
            }
            // Trailing blanks belong between items, not to this one.
            size_t trailing = 0;
            while (!inner.empty() && blank(inner.back())) {
                inner.pop_back();
                ++trailing;
            }
            item.range = span(lines, k, m2 - trailing);
            item.children = parse(inner, depth + 1);
            if (inner_blank && item.children.size() > 1) list.tight = false;
            k = m2;
            if (trailing > 0 && k < lines.size()) {
                const int nind = indent_of(lines[k]);
                Marker nm;
                if (nind < 4 && list_marker(std::string_view(lines[k].text).substr(size_t(nind)), nm) &&
                    nm.ordered == first.ordered && nm.ch == first.ch) {
                    blank_between = true;
                }
            }
            list.children.push_back(std::move(item));
        }
        if (blank_between) list.tight = false;
        list.range = span(lines, start, k);
        out.push_back(std::move(list));
    }

    bool reference_def(std::string_view t) {
        if (t.empty() || t[0] != '[' || starts_with(t, "[^")) return false;
        const size_t close = t.find("]:");
        if (close == std::string_view::npos || close < 2) return false;
        const std::string label = normalize_label(t.substr(1, close - 1));
        std::string_view rest = trim(t.substr(close + 2));
        if (rest.empty()) return false;
        std::string href;
        size_t i = 0;
        if (rest[0] == '<') {
            const size_t e = rest.find('>');
            if (e == std::string_view::npos) return false;
            href = std::string(rest.substr(1, e - 1));
            i = e + 1;
        } else {
            while (i < rest.size() && !is_space(rest[i])) ++i;
            href = std::string(rest.substr(0, i));
        }
        std::string_view tail = trim(rest.substr(i));
        std::string title;
        if (!tail.empty()) {
            const char open = tail[0];
            const char closer = open == '(' ? ')' : open;
            if ((open != '"' && open != '\'' && open != '(') || tail.size() < 2 || tail.back() != closer) return false;
            title = std::string(tail.substr(1, tail.size() - 2));
        }
        m_cx.doc.references.try_emplace(label, unescape(href), unescape(title));
        return true;
    }

    void paragraph(const Lines& lines, size_t& k, std::vector<Block>& out) {
        // Link reference definitions sit at the start of a paragraph.
        while (k < lines.size() && !blank(lines[k]) && indent_of(lines[k]) < 4 &&
               reference_def(trim(lines[k].text))) {
            ++k;
        }
        if (k >= lines.size() || blank(lines[k])) return;
        const size_t start = k;
        std::string text(std::string_view(lines[k].text).substr(size_t(indent_of(lines[k]))));
        ++k;
        while (k < lines.size()) {
            const Line& l = lines[k];
            const int ind = indent_of(l);
            const std::string_view t = std::string_view(l.text).substr(size_t(std::min(ind, 3)));
            if (blank(l)) break;
            if (ind < 4 && !t.empty() && (t[0] == '=' || t[0] == '-')) {
                const std::string_view tt = trim(t);
                bool all = !tt.empty();
                for (char c : tt) all = all && c == tt[0];
                if (all) {
                    Block h;
                    h.kind = BlockKind::Heading;
                    h.level = tt[0] == '=' ? 1 : 2;
                    while (!text.empty() && is_space(text.back())) text.pop_back();
                    h.text = std::move(text);
                    h.range = span(lines, start, k + 1);
                    out.push_back(std::move(h));
                    ++k;
                    return;
                }
            }
            if (interrupts(l)) break;
            std::vector<Align> aligns;
            if (m_opt.gfm && t.find('|') != std::string_view::npos && k + 1 < lines.size() &&
                delimiter_row(lines[k + 1].text, aligns) && split_row(t).size() == aligns.size()) {
                break;
            }
            text.push_back('\n');
            text += std::string(std::string_view(l.text).substr(size_t(ind)));
            ++k;
        }
        while (!text.empty() && is_space(text.back())) text.pop_back();
        Block p;
        p.kind = BlockKind::Paragraph;
        p.text = std::move(text);
        p.range = span(lines, start, k);
        out.push_back(std::move(p));
    }
};

// ── Inline phase ────────────────────────────────────────────────────────────

void inline_pass(std::vector<Block>& blocks, const InlineContext& cx) {
    for (Block& b : blocks) {
        switch (b.kind) {
            case BlockKind::Paragraph:
            case BlockKind::Heading:
                b.inlines = parse_inlines(b.text, b.range.begin, cx);
                break;
            case BlockKind::Callout:
            case BlockKind::Details: {
                const uint32_t at = uint32_t(b.level);
                b.level = 0;
                b.inlines = parse_inlines(b.text, at, cx);
                break;
            }
            case BlockKind::Table:
                for (auto& row : b.rows) {
                    for (TableCell& cell : row) {
                        if (cell.content.size() == 1 && cell.content[0].kind == InlineKind::Text) {
                            const std::string raw = std::move(cell.content[0].text);
                            cell.content = parse_inlines(raw, cell.range.begin, cx);
                        }
                    }
                }
                break;
            default: break;
        }
        inline_pass(b.children, cx);
    }
}

void assign_ids(std::vector<Block>& blocks, std::map<std::string, int, std::less<>>& seen) {
    for (Block& b : blocks) {
        if (b.kind == BlockKind::Heading) {
            std::string id = slug(plain_text(b.inlines));
            if (id.empty()) id = "section";
            const int n = seen[id]++;
            if (n > 0) id += "-" + std::to_string(n);
            b.id = std::move(id);
        }
        assign_ids(b.children, seen);
    }
}

} // namespace

Document parse(std::string_view source, const Options& options) {
    Document doc;
    BlockCx cx{options, doc, {}};
    BlockParser parser(cx);
    doc.blocks = parser.parse(split_lines(source, 0), 0);

    std::vector<std::string> order;
    InlineContext icx;
    icx.options = &options;
    icx.references = &doc.references;
    icx.footnote_labels = &cx.footnote_labels;
    icx.footnote_order = &order;
    inline_pass(doc.blocks, icx);
    // Footnote bodies are parsed after the text that references them, so
    // their own references (rare) number after the document's.
    for (Footnote& fn : doc.footnotes) inline_pass(fn.blocks, icx);

    for (Footnote& fn : doc.footnotes) {
        for (size_t i = 0; i < order.size(); ++i) {
            if (order[i] == fn.label) fn.number = int(i) + 1;
        }
    }
    // Referenced ones in reference order; unreferenced definitions are dropped
    // (as GitHub does).
    doc.footnotes.erase(std::remove_if(doc.footnotes.begin(), doc.footnotes.end(),
                                       [](const Footnote& f) { return f.number == 0; }),
                        doc.footnotes.end());
    std::stable_sort(doc.footnotes.begin(), doc.footnotes.end(),
                     [](const Footnote& a, const Footnote& b) { return a.number < b.number; });

    std::map<std::string, int, std::less<>> seen;
    assign_ids(doc.blocks, seen);
    return doc;
}

std::vector<Inline> parse_inline(std::string_view source, const Options& options) {
    std::vector<std::string> order;
    std::set<std::string, std::less<>> labels;
    InlineContext icx;
    icx.options = &options;
    icx.footnote_labels = &labels;
    icx.footnote_order = &order;
    return parse_inlines(source, 0, icx);
}

} // namespace bamboo::markdown