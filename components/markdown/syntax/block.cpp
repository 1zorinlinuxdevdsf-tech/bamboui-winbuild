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
// paragraph, heading, cell and title. The line model keeps raw bytes and exact
// source offsets (tabs stay intact inside code/containers while tab stops are
// honoured for indentation), so block ranges, task offsets, fence ranges and
// table cell ranges are exact. Data-driven helpers live in table.cpp,
// frontmatter.cpp, extensions.cpp and unicode.cpp.

#include "syntax_internal.hpp"
#include "frontmatter.hpp"
#include "table.hpp"

#include <bamboo/components/markdown/MarkdownApi.hpp>

#include <algorithm>
#include <array>
#include <cctype>
#include <limits>
#include <map>
#include <set>

namespace bamboo::markdown {

namespace {

using namespace detail;

using Lines = std::vector<Line>;

struct BlockCx {
    const Options& opt;
    Document& doc;
    std::string_view source{};
    std::set<std::string, std::less<>> footnote_labels;
    const std::vector<MarkdownExtension>* extensions = nullptr;
    std::map<std::string, Block, std::less<>>* inline_footnotes = nullptr;
    int inline_footnote_counter = 0;
    size_t block_count = 0;
    bool truncated = false;
};

bool blank(const Line& l) { return line_blank(l); }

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

bool setext_underline(std::string_view t, int& level) {
    t = trim(t);
    if (t.empty()) return false;
    const char c = t[0];
    if (c != '=' && c != '-') return false;
    for (char ch : t) {
        if (ch != c) return false;
    }
    level = c == '=' ? 1 : 2;
    return true;
}

struct Marker {
    bool ordered = false;
    char ch = 0;     // bullet char or ordered delimiter
    int number = 1;
    int width = 0;   // marker width in visual columns
    size_t bytes = 0; // marker byte length (digits + delimiter)
    bool empty = false; // nothing after the marker
};

bool list_marker(std::string_view t, Marker& m) {
    if (t.empty()) return false;
    if (t[0] == '-' || t[0] == '+' || t[0] == '*') {
        if (t.size() > 1 && t[1] != ' ' && t[1] != '\t') return false;
        m = Marker{false, t[0], 1, 1, 1, trim(t.substr(1)).empty()};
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
    m = Marker{true, t[n], number, int(n) + 1, n + 1, trim(t.substr(n + 1)).empty()};
    return true;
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
    while (e < t.size() && is_alnum(t[e])) ++e;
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

struct CalloutHead {
    std::string type{};
    int fold = 0;
    std::string title{};
    size_t title_byte = 0; // byte index in line text where title begins
};

bool github_alert_type(std::string_view type) {
    static constexpr std::string_view kTypes[] = {"note", "tip", "important", "warning", "caution"};
    for (std::string_view t : kTypes) {
        if (type == t) return true;
    }
    return false;
}

bool callout_head(std::string_view t, const Options& opt, CalloutHead& out) {
    if (!starts_with(t, "[!")) return false;
    const size_t close = t.find(']');
    if (close == std::string_view::npos || close < 3) return false;
    std::string type;
    for (char c : t.substr(2, close - 2)) {
        if (!is_alnum(c) && c != '-' && c != '_') return false;
        type.push_back(lower(c));
    }
    if (type.empty()) return false;
    if (!opt.obsidian && !opt.gfm) return false;
    if (!opt.obsidian && opt.gfm && !github_alert_type(type)) return false;
    out = CalloutHead{};
    out.type = type;
    size_t rest = close + 1;
    if (opt.obsidian && rest < t.size() && (t[rest] == '+' || t[rest] == '-')) {
        out.fold = t[rest] == '+' ? 1 : -1;
        ++rest;
    }
    if (opt.obsidian) {
        while (rest < t.size() && (t[rest] == ' ' || t[rest] == '\t')) ++rest;
        out.title_byte = rest;
        out.title = std::string(trim(t.substr(rest)));
    } else {
        // GitHub alerts do not take a custom title or fold marker; anything
        // after the type is ignored (the default label is rendered).
        out.fold = 0;
        out.title_byte = t.size();
        out.title.clear();
    }
    return true;
}

// Parses a heading attribute suffix: {#id .class key=value}. Returns the
// cleaned text end position (before optional spaces + attribute block).
bool parse_heading_attrs(std::string_view body, std::string& id,
                         std::vector<std::string>& classes, size_t& cleaned_end) {
    cleaned_end = body.size();
    if (body.size() < 3 || body.back() != '}') return false;
    const size_t open = body.rfind('{');
    if (open == std::string_view::npos || open == 0) return false;
    if (open > 0 && body[open - 1] != ' ' && body[open - 1] != '\t') return false;
    const std::string_view inner = body.substr(open + 1, body.size() - open - 2);
    if (inner.find_first_of("#.") == std::string_view::npos) return false;
    std::string parsed_id;
    std::vector<std::string> parsed_classes;
    bool seen = false;
    size_t i = 0;
    while (i < inner.size()) {
        while (i < inner.size() && is_space(inner[i])) ++i;
        if (i >= inner.size()) break;
        if (inner[i] == '#') {
            ++i;
            const size_t b = i;
            while (i < inner.size() && !is_space(inner[i]) && inner[i] != '#' && inner[i] != '.') ++i;
            if (i > b) {
                parsed_id.assign(inner.substr(b, i - b));
                seen = true;
            }
        } else if (inner[i] == '.') {
            ++i;
            const size_t b = i;
            while (i < inner.size() && !is_space(inner[i]) && inner[i] != '#' && inner[i] != '.') ++i;
            if (i > b) {
                parsed_classes.emplace_back(inner.substr(b, i - b));
                seen = true;
            }
        } else {
            const size_t b = i;
            while (i < inner.size() && !is_space(inner[i])) ++i;
            const std::string_view token = inner.substr(b, i - b);
            const size_t eq = token.find('=');
            if (eq != std::string_view::npos) {
                // Recognised attribute syntax; ignore key/value pairs for now
                // but consume them so the block is stripped cleanly.
                const std::string_view key = token.substr(0, eq);
                if (key == "id" && !parsed_id.empty()) parsed_id.clear();
                seen = true;
            }
        }
    }
    if (!seen) return false;
    // Trim whitespace before the attribute block.
    size_t e = open;
    while (e > 0 && is_space(body[e - 1])) --e;
    cleaned_end = e;
    if (!parsed_id.empty()) id = parsed_id;
    classes.insert(classes.end(), parsed_classes.begin(), parsed_classes.end());
    return true;
}

bool trailing_block_id(std::string_view text, std::string& id, size_t& new_len) {
    size_t e = text.size();
    while (e > 0 && (text[e - 1] == ' ' || text[e - 1] == '\t')) --e;
    if (e < 2 || text[e - 1] == ']' || text[e - 1] == ')') return false;
    size_t b = e;
    while (b > 0 && (is_alnum(text[b - 1]) || text[b - 1] == '-' || text[b - 1] == '_')) --b;
    if (b == e || b == 0 || text[b - 1] != '^') return false;
    const size_t caret = b - 1;
    if (caret > 0 && text[caret - 1] != ' ' && text[caret - 1] != '\t' && text[caret - 1] != '\n') {
        return false;
    }
    id.assign(text.substr(b, e - b));
    size_t cut = caret;
    while (cut > 0 && (text[cut - 1] == ' ' || text[cut - 1] == '\t')) --cut;
    new_len = cut;
    return true;
}

// Builds a source map for a text slice copied from a line.
std::vector<uint32_t> dense_map(size_t length, uint32_t start) {
    std::vector<uint32_t> map;
    map.reserve(length + 1);
    for (size_t i = 0; i <= length; ++i) map.push_back(start + uint32_t(i));
    return map;
}

struct MapBuilder {
    std::string text;
    std::vector<uint32_t> map; // size == text.size() + 1 when non-empty

    void append(std::string_view bytes, uint32_t source_start) {
        if (!map.empty()) map.pop_back(); // old end sentinel
        for (size_t i = 0; i < bytes.size(); ++i) {
            text.push_back(bytes[i]);
            map.push_back(source_start + uint32_t(i));
        }
        map.push_back(source_start + uint32_t(bytes.size()));
    }
    void append_byte(char c, uint32_t source_offset) {
        if (!map.empty()) map.pop_back();
        text.push_back(c);
        map.push_back(source_offset);
        map.push_back(source_offset);
    }
    void finish(uint32_t end_offset) {
        if (map.empty()) map.push_back(end_offset);
        else map.back() = end_offset;
    }
};

class BlockParser {
public:
    BlockParser(BlockCx& cx) : m_cx(cx), m_opt(cx.opt) {}

    bool interrupts(const Line& l) const {
        if (blank(l)) return true;
        const int indent = line_indent(l);
        if (indent >= 4) return false;
        const Line stripped = strip_columns(l, indent);
        const std::string_view t = stripped.text;
        Fence f;
        Marker m;
        std::string label;
        size_t content = 0;
        if (atx_level(t) || thematic_break(t) || fence_open(t, f) || (!t.empty() && t[0] == '>')) {
            return true;
        }
        if (m_opt.math && (starts_with(t, "$$") || starts_with(t, "\\["))) return true;
        if (m_opt.html && html_block_start(t) && !starts_with_ci(t, "<a") &&
            !starts_with_ci(t, "<img") && !starts_with_ci(t, "<br")) {
            return true;
        }
        if (list_marker(t, m) && !m.empty && (!m.ordered || m.number == 1)) return true;
        if (m_opt.gfm && footnote_def(t, label, content)) return true;
        if (m_opt.obsidian && starts_with(t, "%%")) return true;
        if (m_opt.obsidian && m_opt.containers && starts_with(t, ":::")) return true;
        if (m_opt.obsidian && m_opt.toc &&
            (starts_with_ci(trim(t), "[toc]") || starts_with_ci(trim(t), "[[toc]]"))) {
            return true;
        }
        return false;
    }

    std::vector<Block> parse(const Lines& lines, int depth) {
        std::vector<Block> out;
        size_t k = 0;
        while (k < lines.size()) {
            if (m_cx.block_count >= m_opt.max_blocks) {
                m_cx.truncated = true;
                break;
            }
            const Line& line = lines[k];
            if (blank(line)) {
                ++k;
                continue;
            }
            const int raw_indent = line_indent(line);
            const Line top = strip_columns(line, std::min(raw_indent, 3));
            const std::string_view t = top.text;

            if (depth == 0 && k == 0 && m_opt.frontmatter && frontmatter(lines, k, out)) {
                continue;
            }
            if (m_opt.obsidian && m_opt.containers && starts_with(t, ":::") && depth < m_opt.max_depth) {
                if (container(lines, k, depth, out)) continue;
            }
            if (m_opt.obsidian && starts_with(t, "%%")) {
                comment(lines, k);
                continue;
            }
            // Extension block rules run before built-in constructs so a host
            // can add syntax without modifying the parser.
            if (m_cx.extensions) {
                if (try_extension_block(lines, k, depth, out)) continue;
            }
            if (raw_indent >= 4) {
                indented_code(lines, k, out);
                continue;
            }
            Fence fence;
            if (fence_open(t, fence)) {
                fenced_code(lines, k, raw_indent, fence, out);
                continue;
            }
            if (m_opt.math && (starts_with(t, "$$") || starts_with(t, "\\["))) {
                math_block(lines, k, out);
                continue;
            }
            if (const int level = atx_level(t)) {
                heading(line, top, level, out);
                ++k;
                continue;
            }
            if (thematic_break(t)) {
                Block b;
                b.kind = BlockKind::ThematicBreak;
                b.range = {line.offset, line.end};
                emit(out, std::move(b));
                ++k;
                continue;
            }
            if (!t.empty() && t[0] == '>' && depth < m_opt.max_depth) {
                quote(lines, k, depth, out);
                continue;
            }
            if (m_opt.html && starts_with_ci(t, "<details")) {
                if (depth < m_opt.max_depth && details(lines, k, depth, out)) continue;
                html(lines, k, out);
                continue;
            }
            if (m_opt.html && html_block_start(t)) {
                html(lines, k, out);
                continue;
            }
            std::string label;
            size_t content = 0;
            if (m_opt.gfm && footnote_def(t, label, content)) {
                footnote(lines, k, depth, label, content, out);
                continue;
            }
            std::vector<Align> aligns;
            if (m_opt.gfm && t.find('|') != std::string_view::npos && k + 1 < lines.size()) {
                const Line& next = lines[k + 1];
                const int nind = line_indent(next);
                if (nind < 4) {
                    const Line ns = strip_columns(next, std::min(nind, 3));
                    if (parse_table_delimiter(ns.text, aligns, m_opt.max_columns)) {
                        const TableRowSplit header_split = split_table_row(top.text);
                        if (header_split.cells.size() == aligns.size()) {
                            table(lines, k, raw_indent, aligns, out);
                            continue;
                        }
                    }
                }
            }
            Marker marker;
            if (list_marker(t, marker)) {
                if (depth < m_opt.max_depth) {
                    list(lines, k, depth, out);
                    continue;
                }
            }
            if (m_opt.obsidian && m_opt.toc) {
                const std::string_view tt = trim(t);
                if (starts_with_ci(tt, "[toc]") || starts_with_ci(tt, "[[toc]]")) {
                    Block toc;
                    toc.kind = BlockKind::Toc;
                    toc.range = {line.offset, line.end};
                    emit(out, std::move(toc));
                    ++k;
                    continue;
                }
            }
            if (m_opt.definitions && definition_list(lines, k, depth, out)) continue;
            paragraph(lines, k, depth, out);
        }
        return out;
    }

private:
    BlockCx& m_cx;
    const Options& m_opt;

    void emit(std::vector<Block>& out, Block b) {
        if (m_cx.block_count >= m_opt.max_blocks) {
            m_cx.truncated = true;
            return;
        }
        ++m_cx.block_count;
        out.push_back(std::move(b));
    }

    static SourceRange span(const Lines& lines, size_t b, size_t e) {
        if (b >= e || b >= lines.size()) return {};
        const size_t last = std::min(e, lines.size()) - 1;
        return {lines[b].offset, lines[last].end};
    }

    bool try_extension_block(const Lines& lines, size_t& k, int depth, std::vector<Block>& out) {
        if (!m_cx.extensions) return false;
        for (auto it = m_cx.extensions->rbegin(); it != m_cx.extensions->rend(); ++it) {
            for (const BlockRule& rule : it->block_rules) {
                if (!rule.match) continue;
                BlockRuleContext rcx{m_opt, m_cx.source, depth, m_opt.max_depth};
                std::vector<Block> produced;
                size_t consumed = 0;
                if (rule.match(lines[k].text, lines[k].offset, rcx, produced, consumed) &&
                    consumed > 0) {
                    for (Block& b : produced) emit(out, std::move(b));
                    k = std::min(lines.size(), k + consumed);
                    return true;
                }
            }
        }
        return false;
    }

    bool frontmatter(const Lines& lines, size_t& k, std::vector<Block>& out) {
        const std::string_view opener = trim(lines[k].text);
        bool toml = false;
        if (opener == "---") {
            toml = false;
        } else if (opener == "+++") {
            toml = true;
        } else {
            return false;
        }
        size_t m = k + 1;
        while (m < lines.size()) {
            const std::string_view t = trim(lines[m].text);
            if (toml ? t == "+++" : (t == "---" || t == "...")) break;
            ++m;
        }
        if (m >= lines.size()) return false;
        if (m == k + 1) {
            // Empty frontmatter is valid.
        }
        if (lines[m].offset - lines[k].offset > m_opt.max_frontmatter_bytes) return false;
        FrontmatterData data;
        data.toml = toml;
        parse_frontmatter(lines, k + 1, m, data);
        for (auto& [key, value] : data.properties) m_cx.doc.properties.emplace_back(key, value);
        for (Property& p : data.info) m_cx.doc.property_info.push_back(std::move(p));
        Block b;
        b.kind = BlockKind::Frontmatter;
        b.range = span(lines, k, m + 1);
        b.text = std::move(data.body);
        emit(out, std::move(b));
        k = m + 1;
        return true;
    }

    bool container(const Lines& lines, size_t& k, int depth, std::vector<Block>& out) {
        const Line first = strip_columns(lines[k], std::min(line_indent(lines[k]), 3));
        const std::string_view t = first.text;
        if (!starts_with(t, ":::")) return false;
        size_t colons = 0;
        while (colons < t.size() && t[colons] == ':') ++colons;
        if (colons < 3) return false;
        const std::string_view info_line = trim(t.substr(colons));
        // A bare ::: line at top level opens an untyped container only when
        // followed eventually by a close? We accept untyped containers too.
        size_t close_line = lines.size();
        int nest = 1;
        for (size_t m = k + 1; m < lines.size(); ++m) {
            const int ind = line_indent(lines[m]);
            if (ind >= 4) continue;
            const Line s = strip_columns(lines[m], std::min(ind, 3));
            const std::string_view st = s.text;
            if (!starts_with(st, ":::")) continue;
            size_t c = 0;
            while (c < st.size() && st[c] == ':') ++c;
            const std::string_view rest = trim(st.substr(c));
            if (rest.empty()) {
                if (--nest == 0) {
                    close_line = m;
                    break;
                }
            } else if (c >= 3) {
                // Nested opening container.
                ++nest;
            }
        }
        if (close_line >= lines.size()) return false;
        Block b;
        b.kind = BlockKind::Container;
        b.range = {lines[k].offset, lines[close_line].end};
        b.info = std::to_string(colons);
        // Parse "type title" data.
        std::string_view spec = info_line;
        std::string type;
        if (!spec.empty() && spec[0] == '[') {
            const size_t close = spec.find(']');
            if (close != std::string_view::npos) {
                type.assign(spec.substr(1, close - 1));
                spec = trim(spec.substr(close + 1));
            }
        } else {
            size_t end = 0;
            while (end < spec.size() && !is_space(spec[end])) ++end;
            type.assign(spec.substr(0, end));
            spec = trim(spec.substr(end));
        }
        for (char& c : type) c = lower(c);
        b.info = type;
        b.text = std::string(spec);
        const size_t body_start = t.find(spec.empty() ? std::string_view{} : spec);
        const size_t first_non_ws = t.find_first_not_of(" \t:");
        const size_t spec_pos = info_line.empty() ? t.size() : size_t(info_line.data() - t.data());
        if (!b.text.empty()) {
            // Exact title position within the raw first line.
            const size_t p = t.find(spec, spec_pos);
            if (p != std::string_view::npos) {
                b.content_offset = first.offset + uint32_t(p);
                b.source_map = dense_map(b.text.size(), b.content_offset);
            }
        }
        (void)body_start;
        (void)first_non_ws;
        Lines inner;
        for (size_t i = k + 1; i < close_line; ++i) inner.push_back(lines[i]);
        b.children = depth + 1 < m_opt.max_depth ? parse(inner, depth + 1) : std::vector<Block>{};
        if (depth + 1 >= m_opt.max_depth && !inner.empty()) {
            Block p;
            p.kind = BlockKind::Paragraph;
            p.range = span(inner, 0, inner.size());
            MapBuilder mb;
            for (size_t i = 0; i < inner.size(); ++i) {
                if (i) mb.append_byte('\n', inner[i - 1].end);
                mb.append(inner[i].text, inner[i].offset);
            }
            p.text = std::move(mb.text);
            p.source_map = std::move(mb.map);
            p.content_offset = inner.front().offset;
            emit(b.children, std::move(p));
        }
        emit(out, std::move(b));
        k = close_line + 1;
        return true;
    }

    void indented_code(const Lines& lines, size_t& k, std::vector<Block>& out) {
        size_t m = k;
        size_t last = k;
        while (m < lines.size() && (blank(lines[m]) || line_indent(lines[m]) >= 4)) {
            if (!blank(lines[m])) last = m;
            ++m;
        }
        Block b;
        b.kind = BlockKind::CodeBlock;
        b.range = span(lines, k, last + 1);
        for (size_t i = k; i <= last; ++i) {
            if (i != k) b.text.push_back('\n');
            b.text += strip_columns(lines[i], 4).text;
        }
        emit(out, std::move(b));
        k = last + 1;
    }

    void fenced_code(const Lines& lines, size_t& k, int ind, const Fence& fence,
                     std::vector<Block>& out) {
        size_t m = k + 1;
        Block b;
        b.kind = BlockKind::CodeBlock;
        const size_t sp = fence.info.find_first_of(" \t{");
        b.info = unescape(fence.info.substr(0, sp));
        bool closed = false;
        while (m < lines.size()) {
            const Line& l = lines[m];
            const int found = line_indent(l);
            if (found < 4) {
                const Line stripped = strip_columns(l, found);
                if (fence_close(stripped.text, fence)) {
                    closed = true;
                    break;
                }
            }
            if (m > k + 1) b.text.push_back('\n');
            b.text += strip_columns(l, std::min(ind, line_indent(l))).text;
            ++m;
        }
        b.range = span(lines, k, closed ? m + 1 : m);
        emit(out, std::move(b));
        k = closed ? m + 1 : m;
    }

    void math_block(const Lines& lines, size_t& k, std::vector<Block>& out) {
        Block b;
        b.kind = BlockKind::MathBlock;
        const Line first_line = strip_columns(lines[k], std::min(line_indent(lines[k]), 3));
        std::string_view first = trim(first_line.text);
        const bool bracket = starts_with(first, "\\[");
        const std::string_view opener = bracket ? "\\[" : "$$";
        const std::string_view closer = bracket ? "\\]" : "$$";
        first.remove_prefix(opener.size());
        const size_t close = first.find(closer);
        if (close != std::string_view::npos) {
            b.text = std::string(trim(first.substr(0, close)));
            b.range = {lines[k].offset, lines[k].end};
            emit(out, std::move(b));
            ++k;
            return;
        }
        std::string body(trim(first));
        size_t m = k + 1;
        for (; m < lines.size(); ++m) {
            const std::string_view t = trim(lines[m].text);
            const size_t end = t.find(closer);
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
        emit(out, std::move(b));
        k = std::min(m + 1, lines.size());
    }

    void heading(const Line& raw_line, const Line& top, int level, std::vector<Block>& out) {
        const Line after_hashes = strip_bytes(top, size_t(level));
        std::string_view body = trim(after_hashes.text);
        // Byte offset of trimmed body within after_hashes.text.
        size_t lead = 0;
        while (lead < after_hashes.text.size() &&
               (after_hashes.text[lead] == ' ' || after_hashes.text[lead] == '\t')) {
            ++lead;
        }
        // Closing sequence: " ##" at the end.
        size_t end = body.size();
        while (end > 0 && body[end - 1] == '#') --end;
        if (end == 0 || (end > 0 && (body[end - 1] == ' ' || body[end - 1] == '\t'))) {
            body = trim(body.substr(0, end));
        }
        std::string custom_id;
        if (m_opt.heading_attributes) {
            size_t cleaned = body.size();
            if (parse_heading_attrs(body, custom_id, m_classes_scratch, cleaned)) {
                body = trim(body.substr(0, cleaned));
            }
        }
        Block b;
        b.kind = BlockKind::Heading;
        b.level = level;
        b.text = std::string(body);
        b.range = {raw_line.offset, raw_line.end};
        b.content_offset = after_hashes.offset + uint32_t(lead);
        b.source_map = dense_map(b.text.size(), b.content_offset);
        if (!custom_id.empty()) b.id = custom_id;
        if (!m_classes_scratch.empty()) {
            b.classes = m_classes_scratch;
            m_classes_scratch.clear();
        }
        emit(out, std::move(b));
    }

    std::vector<std::string> m_classes_scratch{};

    void comment(const Lines& lines, size_t& k) {
        const std::string_view t = trim(lines[k].text);
        if (t.size() >= 4 && t.substr(t.size() - 2) == "%%") {
            ++k;
            return;
        }
        size_t m = k + 1;
        while (m < lines.size() && lines[m].text.find("%%") == std::string_view::npos) ++m;
        k = std::min(m + 1, lines.size());
    }

    void quote(const Lines& lines, size_t& k, int depth, std::vector<Block>& out) {
        Lines inner;
        std::vector<size_t> inner_line_indices;
        const size_t start = k;
        bool last_para = false;
        while (k < lines.size()) {
            const Line& l = lines[k];
            const int ind = line_indent(l);
            if (ind >= 4) break;
            const Line top = strip_columns(l, ind);
            if (!top.text.empty() && top.text[0] == '>') {
                Line s = strip_one_space(strip_bytes(top, 1));
                last_para = !blank(s);
                inner.push_back(std::move(s));
                inner_line_indices.push_back(k);
                ++k;
                continue;
            }
            if (last_para && !blank(l) && !interrupts(l)) {
                inner.push_back(strip_columns(l, ind));
                inner_line_indices.push_back(k);
                ++k;
                continue;
            }
            break;
        }
        Block b;
        b.range = span(lines, start, k);
        if (inner.empty()) {
            emit(out, std::move(b));
            return;
        }
        CalloutHead head;
        if (callout_head(inner[0].text, m_opt, head)) {
            b.kind = BlockKind::Callout;
            b.info = head.type;
            b.fold = head.fold;
            b.text = head.title;
            b.content_offset = inner[0].offset + uint32_t(head.title_byte);
            b.source_map = dense_map(b.text.size(), b.content_offset);
            inner.erase(inner.begin());
            inner_line_indices.erase(inner_line_indices.begin());
        } else {
            b.kind = BlockKind::Quote;
        }
        b.children = parse(inner, depth + 1);
        emit(out, std::move(b));
    }

    static bool tag_name_at(std::string_view s, size_t pos, std::string_view name, bool closing) {
        // Matches "<name" or "</name" case-insensitively followed by >, /, whitespace or EOL.
        size_t i = pos;
        if (i >= s.size() || s[i] != '<') return false;
        ++i;
        if (closing) {
            if (i >= s.size() || s[i] != '/') return false;
            ++i;
        } else if (i < s.size() && s[i] == '/') {
            return false;
        }
        if (i + name.size() > s.size()) return false;
        for (size_t k = 0; k < name.size(); ++k) {
            if (std::tolower(static_cast<unsigned char>(s[i + k])) !=
                std::tolower(static_cast<unsigned char>(name[k]))) return false;
        }
        i += name.size();
        if (i < s.size()) {
            const char c = s[i];
            if (!(c == '>' || c == '/' || c == ' ' || c == '\t' || c == '\n' || c == '\r')) {
                return false;
            }
        }
        return true;
    }

    static bool attr_open(std::string_view open_tag) {
        // Boolean "open" attribute (not data-open, open="..." etc.).
        size_t i = 0;
        while (i < open_tag.size() && open_tag[i] != '>') ++i;
        // Parse attribute name/value pairs after "<details".
        size_t p = 0;
        while (p < open_tag.size() && open_tag[p] != ' ' && open_tag[p] != '\t' &&
               open_tag[p] != '\n' && open_tag[p] != '>') ++p;
        while (p < open_tag.size()) {
            while (p < open_tag.size() &&
                   (open_tag[p] == ' ' || open_tag[p] == '\t' || open_tag[p] == '\n' ||
                    open_tag[p] == '\r' || open_tag[p] == '/')) ++p;
            if (p >= open_tag.size() || open_tag[p] == '>') break;
            const size_t name_b = p;
            while (p < open_tag.size() && open_tag[p] != '=' && open_tag[p] != ' ' &&
                   open_tag[p] != '\t' && open_tag[p] != '\n' && open_tag[p] != '\r' &&
                   open_tag[p] != '>') ++p;
            const std::string_view name = open_tag.substr(name_b, p - name_b);
            while (p < open_tag.size() &&
                   (open_tag[p] == ' ' || open_tag[p] == '\t' || open_tag[p] == '\n' ||
                    open_tag[p] == '\r')) ++p;
            if (p < open_tag.size() && open_tag[p] == '=') {
                ++p;
                while (p < open_tag.size() && (open_tag[p] == ' ' || open_tag[p] == '\t')) ++p;
                if (p < open_tag.size() && (open_tag[p] == '"' || open_tag[p] == '\'')) {
                    const char q = open_tag[p++];
                    while (p < open_tag.size() && open_tag[p] != q) ++p;
                    if (p < open_tag.size()) ++p;
                } else {
                    while (p < open_tag.size() && open_tag[p] != ' ' && open_tag[p] != '\t' &&
                           open_tag[p] != '\n' && open_tag[p] != '>') ++p;
                }
            } else {
                std::string lower_name(name);
                for (char& c : lower_name) c = char(std::tolower(static_cast<unsigned char>(c)));
                if (lower_name == "open") return true;
            }
        }
        return false;
    }

    bool details(const Lines& lines, size_t& k, int depth, std::vector<Block>& out) {
        // Concatenate lines from k onward into a flat string with a source map.
        MapBuilder all;
        std::vector<uint32_t> line_start_map;
        std::vector<size_t> line_lengths;
        for (size_t i = k; i < lines.size(); ++i) {
            if (i > k) all.append_byte('\n', lines[i - 1].end);
            line_start_map.push_back(uint32_t(all.text.size()));
            line_lengths.push_back(lines[i].text.size());
            all.append(lines[i].text, lines[i].offset);
        }
        const std::string_view s = all.text;
        const Line first = strip_columns(lines[k], std::min(line_indent(lines[k]), 3));
        const size_t base_offset_in_all = lines[k].text.size() - first.text.size();
        if (!tag_name_at(s, base_offset_in_all, "details", false)) return false;
        const size_t open_lt = base_offset_in_all;
        const size_t open_end = s.find('>', open_lt);
        if (open_end == std::string_view::npos) return false;
        // Find matching </details> with nested <details> counting.
        int nest = 1;
        size_t close_pos = std::string_view::npos;
        for (size_t i = open_end + 1; i + 2 < s.size(); ++i) {
            if (s[i] != '<') continue;
            if (tag_name_at(s, i, "details", false)) {
                const size_t end = s.find('>', i);
                if (end == std::string_view::npos) break;
                ++nest;
                i = end;
            } else if (tag_name_at(s, i, "details", true)) {
                const size_t end = s.find('>', i);
                if (end == std::string_view::npos) break;
                if (--nest == 0) {
                    close_pos = i;
                    break;
                }
                i = end;
            }
        }
        if (close_pos == std::string_view::npos) return false;
        // Map close_pos back to line index.
        size_t close_line = k;
        for (size_t i = k; i < lines.size(); ++i) {
            const size_t ls = line_start_map[i - k];
            const size_t le = ls + line_lengths[i - k];
            if (close_pos >= ls && close_pos <= le + 1) {
                close_line = i;
                if (close_pos > le) close_line = std::min(lines.size() - 1, i + 1);
                break;
            }
            close_line = i;
        }
        Block b;
        b.kind = BlockKind::Details;
        b.range = {lines[k].offset, lines[close_line].end};
        b.fold = attr_open(std::string_view(s).substr(open_lt, open_end - open_lt + 1)) ? 1 : -1;

        // Summary: first top-level <summary> inside details.
        size_t body_begin = open_end + 1;
        size_t summary_open = std::string_view::npos;
        size_t search = open_end + 1;
        int dnest = 0;
        while (search < close_pos) {
            if (s[search] != '<') {
                ++search;
                continue;
            }
            if (tag_name_at(s, search, "details", false)) ++dnest;
            else if (tag_name_at(s, search, "details", true) && dnest > 0) --dnest;
            else if (dnest == 0 && tag_name_at(s, search, "summary", false)) {
                summary_open = search;
                break;
            }
            ++search;
        }
        if (summary_open != std::string_view::npos) {
            const size_t summary_gt = s.find('>', summary_open);
            if (summary_gt != std::string_view::npos) {
                // Find matching </summary> (first close; nested summaries are rare).
                size_t summary_close = std::string_view::npos;
                for (size_t i = summary_gt + 1; i < close_pos; ++i) {
                    if (tag_name_at(s, i, "summary", true)) {
                        summary_close = i;
                        break;
                    }
                }
                if (summary_close != std::string_view::npos) {
                    const size_t content_b = summary_gt + 1;
                    std::string_view raw_summary = s.substr(content_b, summary_close - content_b);
                    size_t trim_l = 0, trim_r = raw_summary.size();
                    while (trim_l < trim_r && is_space(raw_summary[trim_l])) ++trim_l;
                    while (trim_r > trim_l && is_space(raw_summary[trim_r - 1])) --trim_r;
                    b.text = std::string(raw_summary.substr(trim_l, trim_r - trim_l));
                    b.content_offset = all.map[content_b + trim_l];
                    b.source_map = dense_map(b.text.size(), b.content_offset);
                    const size_t close_end = s.find('>', summary_close);
                    body_begin = close_end == std::string_view::npos ? summary_close : close_end + 1;
                }
            }
        }
        // Build body lines from [body_begin, close_pos) with exact source offsets.
        Lines inner;
        size_t pos = body_begin;
        while (pos < close_pos) {
            size_t e = s.find('\n', pos);
            if (e == std::string_view::npos || e > close_pos) e = close_pos;
            Line l;
            l.text = std::string(s.substr(pos, e - pos));
            // Trim one leading CR if present (CRLF handled by line splitting).
            if (!l.text.empty() && l.text.back() == '\r') l.text.pop_back();
            l.offset = all.map[pos];
            l.end = l.offset + uint32_t(l.text.size());
            l.column = 0;
            if (!l.text.empty() || pos < close_pos) inner.push_back(std::move(l));
            pos = e + 1;
        }
        // Drop leading/trailing empty lines created by same-line tags.
        while (!inner.empty() && blank(inner.front())) inner.erase(inner.begin());
        while (!inner.empty() && blank(inner.back())) inner.pop_back();
        if (depth + 1 < m_opt.max_depth) {
            b.children = parse(inner, depth + 1);
        } else if (!inner.empty()) {
            Block p;
            p.kind = BlockKind::Paragraph;
            p.range = span(inner, 0, inner.size());
            p.text = inner.front().text;
            p.content_offset = inner.front().offset;
            p.source_map = dense_map(p.text.size(), p.content_offset);
            emit(b.children, std::move(p));
        }
        emit(out, std::move(b));
        k = close_line + 1;
        return true;
    }

    void html(const Lines& lines, size_t& k, std::vector<Block>& out) {
        const std::string_view first = trim(strip_columns(lines[k], std::min(line_indent(lines[k]), 3)).text);
        const bool comment = starts_with(first, "<!--");
        const bool script = starts_with_ci(first, "<script") || starts_with_ci(first, "<style");
        size_t m = k;
        std::string text;
        while (m < lines.size()) {
            if (!comment && !script && blank(lines[m])) break;
            if (m > k) text.push_back('\n');
            text += lines[m].text;
            ++m;
            if (comment && text.find("-->") != std::string::npos) break;
            if (script && (text.find("</script>") != std::string::npos ||
                           text.find("</style>") != std::string::npos)) break;
        }
        Block b;
        b.kind = BlockKind::Html;
        b.text = std::move(text);
        b.range = span(lines, k, m);
        emit(out, std::move(b));
        k = m;
    }

    void footnote(const Lines& lines, size_t& k, int depth, const std::string& label,
                  size_t content, std::vector<Block>& out) {
        const int ind = line_indent(lines[k]);
        Lines inner;
        const Line top = strip_columns(lines[k], std::min(ind, 3));
        Line first = strip_bytes(top, content);
        if (m_opt.gfm && !first.text.empty() && first.text[0] == ' ') first = strip_bytes(first, 1);
        inner.push_back(std::move(first));
        size_t m = k + 1;
        bool prev_blank = false;
        size_t last_line = k;
        while (m < lines.size()) {
            const Line& l = lines[m];
            if (blank(l)) {
                inner.push_back(Line{"", l.offset, l.end, 0});
                prev_blank = true;
                ++m;
                continue;
            }
            if (line_indent(l) >= 2) {
                inner.push_back(strip_columns(l, 4));
                prev_blank = false;
                last_line = m;
                ++m;
                continue;
            }
            if (!prev_blank && !interrupts(l)) {
                inner.push_back(strip_columns(l, std::min(line_indent(l), 3)));
                prev_blank = false;
                last_line = m;
                ++m;
                continue;
            }
            break;
        }
        while (!inner.empty() && blank(inner.back())) inner.pop_back();
        const bool duplicate = m_cx.footnote_labels.count(label) > 0;
        if (!duplicate && m_cx.doc.footnotes.size() < m_opt.max_footnotes) {
            Footnote fn;
            fn.label = label;
            fn.range = span(lines, k, last_line + 1);
            if (depth + 1 < m_opt.max_depth) {
                fn.blocks = parse(inner, depth + 1);
            } else if (!inner.empty()) {
                Block p;
                p.kind = BlockKind::Paragraph;
                p.range = span(inner, 0, inner.size());
                p.text = inner.front().text;
                p.content_offset = inner.front().offset;
                p.source_map = dense_map(p.text.size(), p.content_offset);
                emit(fn.blocks, std::move(p));
            }
            m_cx.doc.footnotes.push_back(std::move(fn));
        }
        m_cx.footnote_labels.insert(label);
        k = m;
        (void)out;
    }

    static TableCell make_empty_cell(uint32_t at) {
        TableCell cell;
        cell.range = {at, at};
        return cell;
    }

    void table(const Lines& lines, size_t& k, int indent_hint, const std::vector<Align>& aligns,
               std::vector<Block>& out) {
        Block b;
        b.kind = BlockKind::Table;
        b.aligns = aligns;
        const size_t columns = aligns.size();
        auto add_row = [&](const Line& l) {
            const int ind = std::min(line_indent(l), 3);
            const Line top = strip_columns(l, ind);
            std::vector<ParsedTableCell> parsed =
                parse_table_cells(top.text, top.offset, {}, columns);
            std::vector<TableCell> cells;
            cells.reserve(columns);
            for (size_t i = 0; i < columns; ++i) {
                if (i < parsed.size()) {
                    TableCell cell;
                    cell.range = parsed[i].range;
                    cell.content_offset = parsed[i].range.begin;
                    cell.source_map = std::move(parsed[i].source_map);
                    Inline raw;
                    raw.kind = InlineKind::Text;
                    raw.text = std::move(parsed[i].text);
                    raw.range = cell.range;
                    cell.content.push_back(std::move(raw));
                    cells.push_back(std::move(cell));
                } else {
                    cells.push_back(make_empty_cell(l.end));
                }
            }
            b.rows.push_back(std::move(cells));
        };
        const size_t start = k;
        add_row(lines[k]);
        k += 2; // header + delimiter
        while (k < lines.size() && !blank(lines[k]) && b.rows.size() < m_opt.max_table_rows) {
            const Line& l = lines[k];
            const int ind = line_indent(l);
            if (ind >= 4) break;
            const Line top = strip_columns(l, ind);
            const std::string_view t = top.text;
            Fence f;
            if (!t.empty() && (t[0] == '>' || atx_level(t) || fence_open(t, f) || thematic_break(t))) {
                break;
            }
            if (const std::string_view tt = trim(t);
                starts_with_ci(tt, "table:")) {
                b.caption = std::string(trim(tt.substr(6)));
                ++k;
                break;
            }
            add_row(l);
            ++k;
        }
        // Pandoc-style caption on the following line (no blank line required).
        if (k < lines.size() && b.caption.empty() && !blank(lines[k])) {
            const int ind = line_indent(lines[k]);
            if (ind < 4) {
                const std::string_view tt = trim(strip_columns(lines[k], ind).text);
                if (starts_with_ci(tt, "table:")) {
                    b.caption = std::string(trim(tt.substr(6)));
                    ++k;
                }
            }
        }
        b.range = span(lines, start, k);
        emit(out, std::move(b));
        (void)indent_hint;
    }

    void list(const Lines& lines, size_t& k, int depth, std::vector<Block>& out) {
        Block list;
        list.kind = BlockKind::List;
        list.container_depth = depth + 1;
        const size_t start = k;
        Marker first;
        {
            const int ind = line_indent(lines[k]);
            list_marker(strip_columns(lines[k], std::min(ind, 3)).text, first);
        }
        list.ordered = first.ordered;
        list.start = first.number;
        list.marker = first.ch;
        bool blank_between = false;

        while (k < lines.size()) {
            const Line& l = lines[k];
            const int ind = line_indent(l);
            if (ind >= 4) break;
            const Line top = strip_columns(l, ind);
            const std::string_view t = top.text;
            Marker m;
            if (!list_marker(t, m) || m.ordered != first.ordered || m.ch != first.ch) break;
            if (thematic_break(t)) break;

            // Spaces after the marker: 1..4 columns use that amount; 0/5+ use 1.
            const Line after_marker = strip_bytes(top, m.bytes);
            int sp = 0;
            {
                int col = after_marker.column;
                for (size_t i = 0; i < after_marker.text.size(); ++i) {
                    const char c = after_marker.text[i];
                    if (c == ' ') {
                        ++sp;
                        ++col;
                    } else if (c == '\t') {
                        const int w = 4 - (col % 4);
                        sp += w;
                        col += w;
                    } else {
                        break;
                    }
                }
            }
            if (m.empty) {
                sp = 1;
            } else if (sp == 0 || sp > 4) {
                sp = 1;
            }
            const int content_indent = ind + m.width + sp;

            Block item;
            item.kind = BlockKind::ListItem;
            item.container_depth = depth + 1;
            Lines inner;
            Line firstl = strip_columns(after_marker, sp);
            if (m_opt.gfm && firstl.text.size() >= 3 && firstl.text[0] == '[' &&
                firstl.text[2] == ']' &&
                (firstl.text[1] == ' ' || firstl.text[1] == 'x' || firstl.text[1] == 'X') &&
                (firstl.text.size() == 3 || firstl.text[3] == ' ' || firstl.text[3] == '\t')) {
                item.task = firstl.text[1] == ' ' ? 0 : 1;
                item.task_offset = firstl.offset + 1;
                size_t cut = 3;
                if (firstl.text.size() > 3 && firstl.text[3] == ' ') cut = 4;
                firstl = strip_bytes(firstl, cut);
            }
            inner.push_back(std::move(firstl));
            size_t m2 = k + 1;
            bool prev_blank = false;
            bool inner_blank = false;
            size_t last_nonblank = k;
            while (m2 < lines.size()) {
                const Line& n = lines[m2];
                if (blank(n)) {
                    inner.push_back(Line{"", n.offset, n.end, 0});
                    prev_blank = true;
                    ++m2;
                    continue;
                }
                const int nind = line_indent(n);
                if (nind >= content_indent) {
                    if (prev_blank) inner_blank = true;
                    inner.push_back(strip_columns(n, content_indent));
                    prev_blank = false;
                    last_nonblank = m2;
                    ++m2;
                    continue;
                }
                if (!prev_blank && !interrupts(n)) {
                    Marker nm;
                    const Line ns = strip_columns(n, std::min(nind, 3));
                    if (!list_marker(ns.text, nm)) {
                        inner.push_back(strip_columns(n, nind));
                        last_nonblank = m2;
                        ++m2;
                        continue;
                    }
                }
                break;
            }
            size_t trailing = 0;
            while (!inner.empty() && blank(inner.back())) {
                inner.pop_back();
                ++trailing;
            }
            item.range = span(lines, k, last_nonblank + 1);
            if (depth + 1 < m_opt.max_depth) {
                item.children = parse(inner, depth + 1);
            } else if (!inner.empty()) {
                Block p;
                p.kind = BlockKind::Paragraph;
                p.range = span(inner, 0, inner.size());
                p.text = inner.front().text;
                p.content_offset = inner.front().offset;
                p.source_map = dense_map(p.text.size(), p.content_offset);
                emit(item.children, std::move(p));
            }
            if (inner_blank && item.children.size() > 1) list.tight = false;
            k = m2;
            if (trailing > 0 && k < lines.size()) {
                const int nind = line_indent(lines[k]);
                Marker nm;
                const Line ns = strip_columns(lines[k], std::min(nind, 3));
                if (nind < 4 && list_marker(ns.text, nm) && nm.ordered == first.ordered &&
                    nm.ch == first.ch) {
                    blank_between = true;
                }
            }
            emit(list.children, std::move(item));
        }
        if (blank_between) list.tight = false;
        list.range = span(lines, start, k);
        emit(out, std::move(list));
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
            if ((open != '"' && open != '\'' && open != '(') || tail.size() < 2 ||
                tail.back() != closer) return false;
            title = std::string(tail.substr(1, tail.size() - 2));
        }
        if (m_cx.doc.references.size() >= m_opt.max_references &&
            !m_cx.doc.references.count(label)) {
            return true;
        }
        m_cx.doc.references.try_emplace(label, unescape(href), unescape(title));
        return true;
    }

    bool definition_list(const Lines& lines, size_t& k, int depth, std::vector<Block>& out) {
        if (k + 1 >= lines.size()) return false;
        const int ind = line_indent(lines[k]);
        if (ind >= 4) return false;
        const Line term_top = strip_columns(lines[k], ind);
        const std::string_view term = trim(term_top.text);
        if (term.empty() || term.find_first_of("|") != std::string_view::npos) return false;
        // Avoid treating normal paragraphs/headings/setext as definitions.
        Fence f;
        Marker m;
        if (atx_level(term) || thematic_break(term) || fence_open(term, f) ||
            (list_marker(term, m) && !m.ordered) || term[0] == '>' || term[0] == '<') {
            return false;
        }
        if (m_cx.doc.references.count(normalize_label(term))) return false;
        const Line& next = lines[k + 1];
        const int nind = line_indent(next);
        if (nind >= 4) return false;
        const Line next_top = strip_columns(next, nind);
        if (!(starts_with(next_top.text, ": ") || starts_with(next_top.text, ":\t") ||
              starts_with(next_top.text, "~ "))) {
            return false;
        }
        Block b;
        b.kind = BlockKind::Definition;
        b.range = {lines[k].offset, lines[k].end};
        const Line term_line = strip_columns(lines[k], std::min(ind, 3));
        b.text = std::string(term);
        size_t term_start = 0;
        while (term_start < term_line.text.size() && is_space(term_line.text[term_start])) ++term_start;
        b.content_offset = term_line.offset + uint32_t(term_start);
        b.source_map = dense_map(b.text.size(), b.content_offset);
        size_t mline = k + 1;
        while (mline < lines.size() && b.children.size() < m_opt.max_blocks) {
            const int di = line_indent(lines[mline]);
            if (di >= 4) break;
            const Line dt = strip_columns(lines[mline], di);
            const bool colon = starts_with(dt.text, ": ") || starts_with(dt.text, ":\t");
            const bool tilde = starts_with(dt.text, "~ ");
            if (!colon && !tilde) break;
            const Line def_line = strip_one_space(strip_bytes(dt, 1));
            Block p;
            p.kind = BlockKind::Paragraph;
            p.range = {lines[mline].offset, lines[mline].end};
            // Derive range/content from the original source slice.
            const size_t first_non = lines[mline].text.find_first_of(di >= 4 ? "" : ":~");
            (void)first_non;
            // Use the stripped line's exact offset and bytes.
            p.content_offset = def_line.offset;
            p.text = def_line.text;
            p.source_map = dense_map(p.text.size(), p.content_offset);
            if (depth + 1 < m_opt.max_depth) {
                // Definition body is inline/paragraph content for now; nested
                // block constructs can be added by extensions.
                Inline raw;
                raw.kind = InlineKind::Text;
                raw.text = p.text;
                raw.range = p.range;
                p.inlines.push_back(std::move(raw));
            }
            emit(b.children, std::move(p));
            b.range.end = lines[mline].end;
            ++mline;
            // Continuation lines indented >= 2 belong to the definition.
            while (mline < lines.size() && !blank(lines[mline]) &&
                   line_indent(lines[mline]) >= 2) {
                Line cont = strip_columns(lines[mline], 2);
                if (!b.children.empty()) {
                    Block& prev = b.children.back();
                    MapBuilder mb;
                    mb = MapBuilder{};
                    // Rebuild previous text+map with newline + continuation.
                    for (size_t i = 0; i < prev.text.size(); ++i) mb.append_byte(prev.text[i], prev.source_map[i]);
                    const uint32_t nl = lines[mline - 1].end;
                    mb.append_byte('\n', nl);
                    mb.append(cont.text, cont.offset);
                    prev.text = std::move(mb.text);
                    prev.source_map = std::move(mb.map);
                    prev.range.end = lines[mline].end;
                }
                ++mline;
            }
        }
        if (b.children.empty()) return false;
        emit(out, std::move(b));
        k = mline;
        return true;
    }

    void paragraph(const Lines& lines, size_t& k, int depth, std::vector<Block>& out) {
        // Link reference definitions sit at the start of a paragraph.
        while (k < lines.size() && !blank(lines[k]) && line_indent(lines[k]) < 4) {
            const Line top = strip_columns(lines[k], std::min(line_indent(lines[k]), 3));
            if (!reference_def(trim(top.text))) break;
            ++k;
        }
        if (k >= lines.size() || blank(lines[k])) return;
        const size_t start = k;
        MapBuilder mb;
        auto append_line = [&](const Line& l) {
            const int ind = std::min(line_indent(l), 3);
            const Line top = strip_columns(l, ind);
            if (!mb.map.empty()) mb.append_byte('\n', lines[k - 1].end);
            mb.append(top.text, top.offset);
            (void)ind;
        };
        append_line(lines[k]);
        size_t last_line = k;
        ++k;
        // Setext heading underline check on the second line and later.
        bool setext_handled = false;
        while (k < lines.size()) {
            const Line& l = lines[k];
            const int ind = line_indent(l);
            const Line top = strip_columns(l, std::min(ind, 3));
            if (blank(l)) break;
            if (ind < 4) {
                int level = 0;
                if (setext_underline(top.text, level)) {
                    // Trim trailing whitespace from paragraph text.
                    size_t e = mb.text.size();
                    while (e > 0 && is_space(mb.text[e - 1])) --e;
                    mb.text.resize(e);
                    Block h;
                    h.kind = BlockKind::Heading;
                    h.level = level;
                    h.text = mb.text;
                    h.range = {lines[start].offset, l.end};
                    h.content_offset = mb.map.empty() ? lines[start].offset : mb.map.front();
                    h.source_map = mb.map;
                    if (!h.source_map.empty()) h.source_map.resize(h.text.size() + 1);
                    emit(out, std::move(h));
                    ++k;
                    setext_handled = true;
                    break;
                }
            }
            if (interrupts(l)) break;
            // A table header cannot interrupt a paragraph; it must start a block.
            std::vector<Align> aligns;
            if (m_opt.gfm && top.text.find('|') != std::string_view::npos && k + 1 < lines.size()) {
                const Line& nx = lines[k + 1];
                const int nind = line_indent(nx);
                if (nind < 4) {
                    const Line ns = strip_columns(nx, std::min(nind, 3));
                    if (parse_table_delimiter(ns.text, aligns, m_opt.max_columns) &&
                        split_table_row(top.text).cells.size() == aligns.size()) {
                        break;
                    }
                }
            }
            append_line(l);
            last_line = k;
            ++k;
        }
        if (setext_handled) return;
        while (!mb.text.empty() && is_space(mb.text.back())) {
            mb.text.pop_back();
            if (mb.map.size() > 1) mb.map.pop_back();
        }
        if (mb.map.empty()) mb.map.push_back(lines[start].offset);
        // Trailing Obsidian block id: " ^id".
        std::string block_id;
        if (m_opt.obsidian && m_opt.block_ids) {
            size_t new_len = mb.text.size();
            if (trailing_block_id(mb.text, block_id, new_len)) {
                mb.text.resize(new_len);
                if (mb.map.size() > new_len) mb.map.resize(new_len + 1);
            }
        }
        Block p;
        p.kind = BlockKind::Paragraph;
        p.range = span(lines, start, last_line + 1);
        p.text = mb.text;
        p.content_offset = mb.map.empty() ? lines[start].offset : mb.map.front();
        p.source_map = std::move(mb.map);
        if (!block_id.empty()) p.block_id = block_id;
        emit(out, std::move(p));
        (void)depth;
    }
};

// ── Inline phase ────────────────────────────────────────────────────────────

void inline_blocks(std::vector<Block>& blocks, InlineContext& cx) {
    for (Block& b : blocks) {
        auto parse_block_text = [&](uint32_t base, std::vector<uint32_t>& map) {
            InlineContext sub = cx;
            if (map.size() == b.text.size() + 1) {
                sub.source_map = &map;
                sub.map_begin = 0;
            } else {
                sub.source_map = nullptr;
                sub.map_begin = 0;
            }
            b.inlines = parse_inlines(b.text, base, sub);
        };
        switch (b.kind) {
            case BlockKind::Paragraph:
            case BlockKind::Heading:
            case BlockKind::Definition: {
                const uint32_t base = b.content_offset != 0 ? b.content_offset : b.range.begin;
                parse_block_text(base, b.source_map);
                break;
            }
            case BlockKind::Callout:
            case BlockKind::Container:
            case BlockKind::Details: {
                if (!b.text.empty()) {
                    const uint32_t base = b.content_offset != 0 ? b.content_offset : b.range.begin;
                    parse_block_text(base, b.source_map);
                }
                break;
            }
            case BlockKind::Table:
                for (auto& row : b.rows) {
                    for (TableCell& cell : row) {
                        if (cell.content.size() == 1 && cell.content[0].kind == InlineKind::Text) {
                            const std::string raw = std::move(cell.content[0].text);
                            InlineContext sub = cx;
                            if (cell.source_map.size() == raw.size() + 1) {
                                sub.source_map = &cell.source_map;
                                sub.map_begin = 0;
                            } else {
                                sub.source_map = nullptr;
                            }
                            const uint32_t base = cell.content_offset != 0 ? cell.content_offset : cell.range.begin;
                            cell.content = parse_inlines(raw, base, sub);
                        }
                        cell.source_map.clear();
                    }
                }
                break;
            default: break;
        }
        inline_blocks(b.children, cx);
        b.source_map.clear();
    }
}

void assign_ids(std::vector<Block>& blocks, std::map<std::string, int, std::less<>>& seen) {
    for (Block& b : blocks) {
        if (b.kind == BlockKind::Heading) {
            if (b.id.empty()) {
                std::string id = slug(plain_text(b.inlines));
                if (id.empty()) id = "section";
                const int n = seen[id]++;
                if (n > 0) id += "-" + std::to_string(n);
                b.id = std::move(id);
            } else {
                seen[b.id]++;
            }
        }
        assign_ids(b.children, seen);
    }
}

void clear_maps(std::vector<Block>& blocks) {
    for (Block& b : blocks) {
        b.source_map.clear();
        for (auto& row : b.rows) {
            for (TableCell& c : row) c.source_map.clear();
        }
        clear_maps(b.children);
    }
}

uint64_t block_hash(const Block& b) {
    uint64_t h = 0xCBF29CE484222325ull;
    auto mix = [&](uint8_t byte) {
        h ^= byte;
        h *= 0x100000001B3ull;
    };
    auto mix_string = [&](std::string_view s) {
        for (char c : s) mix(uint8_t(c));
        mix(0xFF);
    };
    mix(uint8_t(b.kind));
    mix(uint8_t(uint32_t(b.level) & 0xFF));
    mix(uint8_t(b.ordered ? 1 : 0));
    mix(uint8_t(uint32_t(b.start) & 0xFF));
    mix(uint8_t(uint8_t(b.marker)));
    mix(uint8_t(int8_t(b.task + 1)));
    mix(uint8_t(int8_t(b.fold + 1)));
    mix_string(b.text);
    mix_string(b.info);
    mix_string(b.id);
    mix_string(b.block_id);
    mix_string(plain_text(b.inlines));
    for (const Block& c : b.children) {
        const uint64_t ch = block_hash(c);
        for (int i = 0; i < 8; ++i) mix(uint8_t((ch >> (i * 8)) & 0xFF));
    }
    for (const auto& row : b.rows) {
        for (const TableCell& cell : row) mix_string(plain_text(cell.content));
    }
    return h ? h : 1;
}

void assign_stable_ids(std::vector<Block>& blocks, std::map<uint64_t, int>& seen) {
    for (Block& b : blocks) {
        const uint64_t base = block_hash(b);
        const int n = seen[base]++;
        uint64_t id = base ^ (uint64_t(n) * 0x9E3779B97F4A7C15ull);
        if (id == 0) id = 1;
        b.stable_id = id;
        assign_stable_ids(b.children, seen);
    }
}

void walk_plain_tags(const std::vector<Inline>& inlines, std::vector<std::string>& tags,
                     std::map<std::string, int, std::less<>>& counts) {
    for (const Inline& n : inlines) {
        if (n.kind == InlineKind::Tag) {
            if (!counts.count(n.text)) tags.push_back(n.text);
            counts[n.text]++;
        }
        walk_plain_tags(n.children, tags, counts);
    }
}

void collect_doc_tags(const std::vector<Block>& blocks, std::vector<std::string>& tags,
                      std::map<std::string, int, std::less<>>& counts) {
    for (const Block& b : blocks) {
        walk_plain_tags(b.inlines, tags, counts);
        for (const auto& row : b.rows) {
            for (const TableCell& c : row) walk_plain_tags(c.content, tags, counts);
        }
        collect_doc_tags(b.children, tags, counts);
    }
}

} // namespace

Document parse(std::string_view source, const Options& options) {
    return parse(source, options, {});
}

Document parse(std::string_view source, const Options& options,
               const std::vector<MarkdownExtension>& extensions) {
    Document doc;
    doc.options = options;
    if (source.size() > options.max_input_bytes) source = source.substr(0, options.max_input_bytes);
    uint32_t base = 0;
    if (source.size() >= 3 && static_cast<unsigned char>(source[0]) == 0xEF &&
        static_cast<unsigned char>(source[1]) == 0xBB && static_cast<unsigned char>(source[2]) == 0xBF) {
        base = 3;
        source.remove_prefix(3);
    }
    const std::vector<MarkdownExtension> combined = detail::combined_extensions(extensions);
    BlockCx cx{options, doc, source, {}, &combined};
    std::map<std::string, Block, std::less<>> inline_footnotes;
    cx.inline_footnotes = &inline_footnotes;
    BlockParser parser(cx);
    doc.blocks = parser.parse(split_lines(source, base), 0);
    if (!options.toc && !options.obsidian) {
        // no-op: documented switch is evaluated by the block parser
    }

    std::vector<std::string> order;
    size_t budget = options.max_inlines;
    InlineContext icx;
    icx.options = &options;
    icx.references = &doc.references;
    icx.footnote_labels = &cx.footnote_labels;
    icx.footnote_order = &order;
    icx.extensions = &combined;
    icx.inline_footnotes = &inline_footnotes;
    icx.inline_footnote_counter = &cx.inline_footnote_counter;
    icx.inline_budget = &budget;
    inline_blocks(doc.blocks, icx);
    for (Footnote& fn : doc.footnotes) inline_blocks(fn.blocks, icx);

    // Merge inline footnote definitions as paragraph blocks.
    for (auto& [label, block] : inline_footnotes) {
        if (!doc.footnotes.empty() || true) {
            const bool exists = std::any_of(doc.footnotes.begin(), doc.footnotes.end(),
                                            [&](const Footnote& f) { return f.label == label; });
            if (!exists) {
                Footnote fn;
                fn.label = label;
                fn.range = block.range;
                fn.blocks.push_back(std::move(block));
                doc.footnotes.push_back(std::move(fn));
            }
        }
    }
    for (Footnote& fn : doc.footnotes) {
        for (size_t i = 0; i < order.size(); ++i) {
            if (order[i] == fn.label) fn.number = int(i) + 1;
        }
    }
    // Dedupe definitions by label (keep the first) and drop unreferenced ones.
    std::set<std::string, std::less<>> seen_labels;
    std::vector<Footnote> unique;
    for (Footnote& fn : doc.footnotes) {
        if (fn.number == 0) continue;
        if (!seen_labels.insert(fn.label).second) continue;
        unique.push_back(std::move(fn));
    }
    std::stable_sort(unique.begin(), unique.end(),
                     [](const Footnote& a, const Footnote& b) { return a.number < b.number; });
    doc.footnotes = std::move(unique);

    std::map<std::string, int, std::less<>> seen;
    assign_ids(doc.blocks, seen);
    clear_maps(doc.blocks);
    for (Footnote& fn : doc.footnotes) clear_maps(fn.blocks);

    // Extension postprocessors run once the document is complete.
    for (auto it = combined.rbegin(); it != combined.rend(); ++it) {
        for (auto pit = it->postprocessors.rbegin(); pit != it->postprocessors.rend(); ++pit) {
            if (*pit) (*pit)(doc);
        }
    }
    std::map<uint64_t, int> seen_stable;
    assign_stable_ids(doc.blocks, seen_stable);
    for (Footnote& fn : doc.footnotes) assign_stable_ids(fn.blocks, seen_stable);
    return doc;
}

std::vector<Inline> parse_inline(std::string_view source, const Options& options) {
    std::vector<std::string> order;
    std::set<std::string, std::less<>> labels;
    size_t budget = options.max_inlines;
    const std::vector<MarkdownExtension> combined = combined_extensions({});
    InlineContext icx;
    icx.options = &options;
    icx.footnote_labels = &labels;
    icx.footnote_order = &order;
    icx.extensions = &combined;
    icx.inline_budget = &budget;
    return parse_inlines(source, 0, icx);
}

} // namespace bamboo::markdown
