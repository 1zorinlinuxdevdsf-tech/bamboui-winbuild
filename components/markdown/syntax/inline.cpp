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

// Inline phase: one paragraph's text -> Inline tree. Follows the CommonMark
// algorithm (delimiter runs, a bracket stack, process_emphasis) and adds GFM
// (strikethrough, bare URLs/emails, footnote references), Obsidian
// ([[wikilinks]], ![[embeds]], ==highlight==, #tags, %%comments%%, sup/sub),
// math ($…$, \(…\), \[…\]), inline footnotes (^[text]), a few inline HTML
// tags, smart punctuation and :emoji: shortcodes. Extension rules run first.

#include "syntax_internal.hpp"

#include <bamboo/components/markdown/MarkdownApi.hpp>

#include <algorithm>
#include <iterator>
#include <list>
#include <string>

#include "emoji_data.inc"

namespace bamboo::markdown::detail {

namespace {

using List = std::list<Inline>;
using It = List::iterator;

struct Delim {
    It node;
    char ch;
    int count;
    int orig;
    bool can_open;
    bool can_close;
};

struct Bracket {
    It node;
    bool image;
    bool active;
    size_t delim_bottom;
    size_t start; // index just after '[' in the text
};

bool is_url_char(char c) { return !is_space(c) && c != '<' && c != '>'; }

bool is_email_local(char c) {
    return is_alnum(c) || c == '.' || c == '_' || c == '%' || c == '+' || c == '-';
}

class Parser {
public:
    Parser(std::string_view s, uint32_t base, const InlineContext& cx)
        : m_s(s), m_base(base), m_cx(cx), m_opt(*cx.options),
          m_map_begin(cx.map_begin), m_depth(cx.depth) {}

    std::vector<Inline> run() {
        while (m_i < m_s.size()) {
            if (m_cx.inline_budget && *m_cx.inline_budget == 0) {
                // Budget exhausted: keep the remaining text literal.
                flush();
                Inline rest;
                rest.kind = InlineKind::Text;
                rest.text = std::string(m_s.substr(m_i));
                rest.range = range(m_i, m_s.size());
                if (!rest.text.empty()) m_items.push_back(std::move(rest));
                m_i = m_s.size();
                break;
            }
            step();
        }
        flush();
        process_emphasis(0);
        std::vector<Inline> out;
        out.reserve(m_items.size());
        for (Inline& n : m_items) {
            if (n.kind == InlineKind::Text && n.text.empty()) continue;
            if (n.kind == InlineKind::Text && !out.empty() && out.back().kind == InlineKind::Text) {
                out.back().text += n.text;
                out.back().range.end = n.range.end;
                continue;
            }
            out.push_back(std::move(n));
        }
        return out;
    }

private:
    std::string_view m_s;
    uint32_t m_base;
    const InlineContext& m_cx;
    const Options& m_opt;
    size_t m_i = 0;
    List m_items;
    std::vector<Delim> m_delims;
    std::vector<Bracket> m_brackets;
    std::string m_pending;
    size_t m_pending_begin = 0;
    size_t m_map_begin = 0;
    int m_depth = 0;

    char at(size_t i) const { return i < m_s.size() ? m_s[i] : '\0'; }
    SourceRange range(size_t b, size_t e) const {
        if (m_cx.source_map) {
            const size_t mb = m_map_begin + b;
            const size_t me = m_map_begin + e;
            if (me < m_cx.source_map->size()) {
                return {(*m_cx.source_map)[mb], (*m_cx.source_map)[me]};
            }
            if (mb < m_cx.source_map->size()) {
                return {(*m_cx.source_map)[mb], (*m_cx.source_map)[mb]};
            }
        }
        return {m_base + uint32_t(b), m_base + uint32_t(e)};
    }

    void consume_budget() {
        if (m_cx.inline_budget && *m_cx.inline_budget > 0) --(*m_cx.inline_budget);
    }

    void text(std::string_view t, size_t begin) {
        if (m_pending.empty()) m_pending_begin = begin;
        m_pending += t;
    }
    void text(char c, size_t begin) {
        if (m_pending.empty()) m_pending_begin = begin;
        m_pending.push_back(c);
    }
    void flush() {
        if (m_pending.empty()) return;
        Inline n;
        n.text = std::move(m_pending);
        n.range = range(m_pending_begin, m_i);
        m_items.push_back(std::move(n));
        m_pending.clear();
    }
    It push(Inline n) {
        flush();
        m_items.push_back(std::move(n));
        consume_budget();
        return std::prev(m_items.end());
    }
    It push(InlineKind kind, std::string t, size_t b, size_t e) {
        Inline n;
        n.kind = kind;
        n.text = std::move(t);
        n.range = range(b, e);
        return push(std::move(n));
    }

    bool word_boundary_before(size_t i) const {
        if (i == 0) return true;
        const char p = m_s[i - 1];
        return is_space(p) || p == '(' || p == '*' || p == '_' || p == '~' || p == '"' ||
               p == '\'' || p == '[' || p == '{' || p == '>';
    }

    bool try_extensions() {
        if (!m_cx.extensions || m_cx.extensions->empty()) return false;
        for (auto it = m_cx.extensions->rbegin(); it != m_cx.extensions->rend(); ++it) {
            for (const InlineRule& rule : it->inline_rules) {
                if (!rule.match) continue;
                InlineRuleContext rcx{m_opt, m_cx.references, m_base, m_depth};
                Inline out;
                size_t consumed = 0;
                if (rule.match(m_s, m_i, rcx, out, consumed) && consumed > 0) {
                    if (out.range.begin == 0 && out.range.end == 0) {
                        out.range = range(m_i, m_i + consumed);
                    }
                    push(std::move(out));
                    m_i += consumed;
                    return true;
                }
            }
        }
        return false;
    }

    void step() {
        if (try_extensions()) return;
        const char c = m_s[m_i];
        switch (c) {
            case '\\': return backslash();
            case '`': return code_span();
            case '*':
            case '_': return delimiter_run(c);
            case '~':
                if (m_opt.gfm && at(m_i + 1) == '~') return delimiter_run(c);
                if (m_opt.super_script && m_opt.obsidian && subscript()) return;
                if (m_opt.gfm) return delimiter_run(c);
                break;
            case '=':
                if (m_opt.obsidian && at(m_i + 1) == '=') return delimiter_run(c);
                break;
            case '^':
                if (m_opt.inline_footnotes && at(m_i + 1) == '[' && m_opt.gfm) {
                    if (inline_footnote()) return;
                }
                if (m_opt.super_script && superscript()) return;
                break;
            case '[': return open_bracket();
            case '!':
                if (at(m_i + 1) == '[') return open_image();
                break;
            case ']': return close_bracket();
            case '<': return angle();
            case '&': {
                size_t j = m_i;
                std::string decoded;
                if (decode_entity(m_s, j, decoded)) {
                    text(decoded, m_i);
                    m_i = j;
                    return;
                }
                break;
            }
            case '$':
                if (m_opt.math && math()) return;
                break;
            case '#':
                if (m_opt.obsidian && tag()) return;
                break;
            case '%':
                if (m_opt.obsidian && at(m_i + 1) == '%') {
                    const size_t close = m_s.find("%%", m_i + 2);
                    if (close != std::string_view::npos) {
                        m_i = close + 2;
                        return;
                    }
                }
                break;
            case ':':
                if (m_opt.emoji && emoji()) return;
                break;
            case '\n': return newline();
            case 'h':
            case 'w':
            case 'H':
            case 'W':
                if (m_opt.gfm && bare_url()) return;
                break;
            default: break;
        }
        if (m_opt.gfm && m_opt.email_autolinks && (is_alnum(c) || c == '.' || c == '_' || c == '%' || c == '+' || c == '-') &&
            bare_email()) {
            return;
        }
        if (m_opt.smart_punctuation && smart_punctuation()) return;
        text(c, m_i);
        ++m_i;
    }

    bool smart_punctuation() {
        const char c = m_s[m_i];
        if (c == '.' && m_i + 2 < m_s.size() && m_s[m_i + 1] == '.' && m_s[m_i + 2] == '.') {
            text("…", m_i);
            m_i += 3;
            return true;
        }
        if (c == '-' && at(m_i + 1) == '-') {
            if (at(m_i + 2) == '-') {
                text("—", m_i);
                m_i += 3;
            } else {
                text("–", m_i);
                m_i += 2;
            }
            return true;
        }
        if (c == '"' || c == '\'') {
            const bool opening = m_i == 0 || is_space(m_s[m_i - 1]) || m_s[m_i - 1] == '(' ||
                                 m_s[m_i - 1] == '[' || m_s[m_i - 1] == '\n';
            if (c == '"') text(opening ? "“" : "”", m_i);
            else text(opening ? "‘" : "’", m_i);
            ++m_i;
            return true;
        }
        return false;
    }

    void backslash() {
        const char n = at(m_i + 1);
        if (n == '\n') {
            push(InlineKind::LineBreak, "", m_i, m_i + 2);
            m_i += 2;
            while (m_i < m_s.size() && (m_s[m_i] == ' ' || m_s[m_i] == '\t')) ++m_i;
            return;
        }
        if (m_opt.math && (n == '(' || n == '[')) {
            const char close = n == '(' ? ')' : ']';
            const std::string_view end_token = n == '(' ? "\\)" : "\\]";
            const size_t close_pos = m_s.find(end_token, m_i + 2);
            if (close_pos != std::string_view::npos && close_pos > m_i + 2) {
                push(InlineKind::Math, std::string(trim(m_s.substr(m_i + 2, close_pos - m_i - 2))),
                     m_i, close_pos + 2);
                m_i = close_pos + 2;
                return;
            }
            (void)close;
        }
        if (is_ascii_punct(n)) {
            text(n, m_i);
            m_i += 2;
            return;
        }
        text('\\', m_i);
        ++m_i;
    }

    void code_span() {
        size_t n = 0;
        while (at(m_i + n) == '`') ++n;
        size_t j = m_i + n;
        while (j < m_s.size()) {
            const size_t found = m_s.find('`', j);
            if (found == std::string_view::npos) break;
            size_t k = 0;
            while (at(found + k) == '`') ++k;
            if (k == n) {
                std::string body(m_s.substr(m_i + n, found - m_i - n));
                for (char& ch : body) {
                    if (ch == '\n') ch = ' ';
                }
                bool all_space = true;
                for (char ch : body) all_space = all_space && ch == ' ';
                if (body.size() >= 2 && body.front() == ' ' && body.back() == ' ' && !all_space) {
                    body = body.substr(1, body.size() - 2);
                }
                push(InlineKind::Code, std::move(body), m_i, found + k);
                m_i = found + k;
                return;
            }
            j = found + k;
        }
        text(m_s.substr(m_i, n), m_i);
        m_i += n;
    }

    void delimiter_run(char c) {
        size_t n = 0;
        while (at(m_i + n) == c) ++n;
        const bool literal = (c == '~' && n > 2) || (c == '=' && n != 2);
        const char prev = m_i == 0 ? '\n' : m_s[m_i - 1];
        const char next = m_i + n < m_s.size() ? m_s[m_i + n] : '\n';
        const bool prev_ws = is_space(prev), next_ws = is_space(next);
        const bool prev_p = is_ascii_punct(prev), next_p = is_ascii_punct(next);
        const bool left = !next_ws && (!next_p || prev_ws || prev_p);
        const bool right = !prev_ws && (!prev_p || next_ws || next_p);
        bool can_open = left, can_close = right;
        if (c == '_') {
            can_open = left && (!right || prev_p);
            can_close = right && (!left || next_p);
        }
        const It node = push(InlineKind::Text, std::string(n, c), m_i, m_i + n);
        if (!literal && (can_open || can_close)) {
            m_delims.push_back(Delim{node, c, int(n), int(n), can_open, can_close});
        }
        m_i += n;
    }

    bool superscript() {
        if (at(m_i) != '^' || at(m_i + 1) == '^' || at(m_i + 1) == '[' || at(m_i + 1) == ' ' ||
            at(m_i + 1) == '\0') return false;
        const size_t close = m_s.find('^', m_i + 1);
        if (close == std::string_view::npos || close == m_i + 1) return false;
        if (m_s.find('\n', m_i + 1) < close) return false;
        const std::string_view body = m_s.substr(m_i + 1, close - m_i - 1);
        if (body.find(' ') != std::string_view::npos) return false;
        push(InlineKind::Superscript, std::string(body), m_i, close + 1);
        m_i = close + 1;
        return true;
    }

    bool subscript() {
        if (at(m_i) != '~' || at(m_i + 1) == '~' || at(m_i + 1) == ' ' || at(m_i + 1) == '\0') {
            return false;
        }
        const size_t close = m_s.find('~', m_i + 1);
        if (close == std::string_view::npos || close == m_i + 1) return false;
        if (m_s.find('\n', m_i + 1) < close) return false;
        const std::string_view body = m_s.substr(m_i + 1, close - m_i - 1);
        if (body.find(' ') != std::string_view::npos) return false;
        push(InlineKind::Subscript, std::string(body), m_i, close + 1);
        m_i = close + 1;
        return true;
    }

    bool inline_footnote() {
        const size_t close = find_bracket_close(m_i + 1);
        if (close == std::string_view::npos || close <= m_i + 2) return false;
        const std::string_view body = m_s.substr(m_i + 2, close - m_i - 2);
        if (body.find('\n') != std::string_view::npos) return false;
        int number = 1;
        std::string label;
        if (m_cx.inline_footnotes && m_cx.inline_footnote_counter) {
            number = ++(*m_cx.inline_footnote_counter);
            label = "inline-" + std::to_string(number);
            InlineContext sub = m_cx;
            sub.depth = m_depth + 1;
            sub.map_begin = m_map_begin + m_i + 2;
            if (sub.depth <= m_opt.max_inline_depth) {
                Block block;
                block.kind = BlockKind::Paragraph;
                block.range = range(m_i + 2, close);
                block.inlines = parse_inlines(body, m_base + uint32_t(m_i + 2), sub);
                block.text = std::string(body);
                block.content_offset = block.range.begin;
                (*m_cx.inline_footnotes)[label] = std::move(block);
            }
        } else {
            label = "inline";
        }
        if (m_cx.footnote_order) {
            if (std::find(m_cx.footnote_order->begin(), m_cx.footnote_order->end(), label) ==
                m_cx.footnote_order->end()) {
                m_cx.footnote_order->push_back(label);
                number = int(m_cx.footnote_order->size());
            }
        }
        It n = push(InlineKind::FootnoteRef, label, m_i, close + 1);
        n->href = std::to_string(number);
        m_i = close + 1;
        return true;
    }

    size_t find_bracket_close(size_t open) const {
        int depth = 0;
        for (size_t j = open + 1; j < m_s.size(); ++j) {
            const char c = m_s[j];
            if (c == '\\') {
                ++j;
                continue;
            }
            if (c == '[') {
                ++depth;
            } else if (c == ']') {
                if (depth == 0) return j;
                --depth;
            }
        }
        return std::string_view::npos;
    }

    void open_bracket() {
        // [[wikilink]]
        if (m_opt.obsidian && at(m_i + 1) == '[') {
            const size_t close = m_s.find("]]", m_i + 2);
            const size_t nl = m_s.find('\n', m_i + 2);
            if (close != std::string_view::npos && (nl == std::string_view::npos || nl > close) &&
                close > m_i + 2) {
                wiki(InlineKind::WikiLink, m_s.substr(m_i + 2, close - m_i - 2), m_i, close + 2);
                m_i = close + 2;
                return;
            }
        }
        // [^footnote]
        if (m_opt.gfm && at(m_i + 1) == '^' && m_cx.footnote_labels) {
            const size_t close = m_s.find(']', m_i + 2);
            if (close != std::string_view::npos && close > m_i + 2) {
                const std::string_view label = m_s.substr(m_i + 2, close - m_i - 2);
                bool ok = true;
                for (char ch : label) ok = ok && !is_space(ch);
                const std::string norm = normalize_label(label);
                if (ok && m_cx.footnote_labels->count(norm)) {
                    int number = 0;
                    auto& order = *m_cx.footnote_order;
                    for (size_t k = 0; k < order.size(); ++k) {
                        if (order[k] == norm) number = int(k) + 1;
                    }
                    if (number == 0) {
                        order.push_back(norm);
                        number = int(order.size());
                    }
                    It n = push(InlineKind::FootnoteRef, norm, m_i, close + 1);
                    n->href = std::to_string(number);
                    m_i = close + 1;
                    return;
                }
            }
        }
        const It node = push(InlineKind::Text, "[", m_i, m_i + 1);
        m_brackets.push_back(Bracket{node, false, true, m_delims.size(), m_i + 1});
        ++m_i;
    }

    void open_image() {
        if (m_opt.obsidian && at(m_i + 2) == '[') {
            const size_t close = m_s.find("]]", m_i + 3);
            const size_t nl = m_s.find('\n', m_i + 3);
            if (close != std::string_view::npos && (nl == std::string_view::npos || nl > close) &&
                close > m_i + 3) {
                wiki(InlineKind::Embed, m_s.substr(m_i + 3, close - m_i - 3), m_i, close + 2);
                m_i = close + 2;
                return;
            }
        }
        const It node = push(InlineKind::Text, "![", m_i, m_i + 2);
        m_brackets.push_back(Bracket{node, true, true, m_delims.size(), m_i + 2});
        m_i += 2;
    }

    void wiki(InlineKind kind, std::string_view body, size_t b, size_t e) {
        Inline n;
        n.kind = kind;
        const size_t bar = body.find('|');
        const std::string_view target = trim(bar == std::string_view::npos ? body : body.substr(0, bar));
        const std::string_view alias = bar == std::string_view::npos ? std::string_view{} : trim(body.substr(bar + 1));
        n.href = std::string(target);
        if (!alias.empty()) {
            n.text = std::string(alias);
        } else {
            std::string shown(target);
            const size_t hash = shown.find('#');
            if (hash != std::string::npos) {
                shown = hash == 0 ? shown.substr(1) : shown.substr(0, hash) + " › " + shown.substr(hash + 1);
            }
            n.text = shown;
        }
        n.range = range(b, e);
        push(std::move(n));
    }

    bool parse_link_tail(size_t j, std::string& href, std::string& title, size_t& end) const {
        if (at(j) != '(') return false;
        ++j;
        auto skip_ws = [&] {
            while (j < m_s.size() && is_space(m_s[j])) ++j;
        };
        skip_ws();
        size_t dest_b = j, dest_e = j;
        if (at(j) == '<') {
            ++j;
            dest_b = j;
            while (j < m_s.size() && m_s[j] != '>' && m_s[j] != '\n' && m_s[j] != '<') {
                if (m_s[j] == '\\' && j + 1 < m_s.size()) ++j;
                ++j;
            }
            if (at(j) != '>') return false;
            dest_e = j;
            ++j;
        } else {
            int depth = 0;
            while (j < m_s.size() && !is_space(m_s[j])) {
                const char ch = m_s[j];
                if (ch == '\\' && j + 1 < m_s.size() && is_ascii_punct(m_s[j + 1])) {
                    j += 2;
                    continue;
                }
                if (ch == '(') ++depth;
                if (ch == ')') {
                    if (depth == 0) break;
                    --depth;
                }
                ++j;
            }
            if (depth != 0) return false;
            dest_e = j;
        }
        const size_t before_ws = j;
        skip_ws();
        std::string t;
        if (j > before_ws && (at(j) == '"' || at(j) == '\'' || at(j) == '(')) {
            const char close = at(j) == '(' ? ')' : at(j);
            const size_t tb = ++j;
            while (j < m_s.size() && m_s[j] != close) {
                if (m_s[j] == '\\' && j + 1 < m_s.size()) ++j;
                ++j;
            }
            if (at(j) != close) return false;
            t = unescape(m_s.substr(tb, j - tb));
            ++j;
            skip_ws();
        }
        if (at(j) != ')') return false;
        href = unescape(m_s.substr(dest_b, dest_e - dest_b));
        title = std::move(t);
        end = j + 1;
        return true;
    }

    void close_bracket() {
        flush();
        if (m_brackets.empty()) {
            text(']', m_i);
            ++m_i;
            return;
        }
        Bracket b = m_brackets.back();
        if (!b.active) {
            m_brackets.pop_back();
            text(']', m_i);
            ++m_i;
            return;
        }
        std::string href, title;
        size_t end = 0;
        bool matched = parse_link_tail(m_i + 1, href, title, end);
        if (!matched && m_cx.references) {
            std::string label;
            size_t after = m_i + 1;
            if (at(after) == '[') {
                const size_t close = m_s.find(']', after + 1);
                if (close != std::string_view::npos) {
                    label = std::string(m_s.substr(after + 1, close - after - 1));
                    after = close + 1;
                    if (label.empty()) label = std::string(m_s.substr(b.start, m_i - b.start));
                }
            } else {
                label = std::string(m_s.substr(b.start, m_i - b.start));
            }
            if (!label.empty()) {
                const auto it = m_cx.references->find(normalize_label(label));
                if (it != m_cx.references->end()) {
                    href = it->second.first;
                    title = it->second.second;
                    end = after;
                    matched = true;
                }
            }
        }
        if (!matched) {
            m_brackets.pop_back();
            text(']', m_i);
            ++m_i;
            return;
        }
        process_emphasis(b.delim_bottom);
        Inline link;
        link.kind = b.image ? InlineKind::Image : InlineKind::Link;
        link.href = std::move(href);
        link.title = std::move(title);
        for (It it = std::next(b.node); it != m_items.end();) {
            link.children.push_back(std::move(*it));
            it = m_items.erase(it);
        }
        if (b.image) {
            link.text = plain_text(link.children);
            link.children.clear();
        }
        link.range = SourceRange{b.node->range.begin, range(0, end).end};
        *b.node = std::move(link);
        m_brackets.pop_back();
        if (!b.image) {
            for (Bracket& o : m_brackets) {
                if (!o.image) o.active = false;
            }
        }
        m_i = end;
    }

    void angle() {
        const std::string_view rest = m_s.substr(m_i);
        const size_t close = m_s.find('>', m_i + 1);
        if (close != std::string_view::npos) {
            const std::string_view inner = m_s.substr(m_i + 1, close - m_i - 1);
            bool has_space = false;
            for (char ch : inner) has_space = has_space || is_space(ch) || ch == '<';
            if (!has_space && !inner.empty()) {
                const size_t colon = inner.find(':');
                const bool scheme = colon != std::string_view::npos && colon >= 2 && colon <= 32 &&
                                    is_alnum(inner[0]) && !inner.substr(0, colon).empty();
                const size_t at_sign = inner.find('@');
                if (scheme || (at_sign != std::string_view::npos && at_sign > 0 &&
                               inner.find('.', at_sign) != std::string_view::npos)) {
                    Inline n;
                    n.kind = InlineKind::Link;
                    n.href = scheme ? std::string(inner) : "mailto:" + std::string(inner);
                    Inline label;
                    label.text = std::string(inner);
                    label.range = range(m_i + 1, close);
                    n.children.push_back(std::move(label));
                    n.range = range(m_i, close + 1);
                    push(std::move(n));
                    m_i = close + 1;
                    return;
                }
            }
        }
        if (starts_with_ci(rest, "<br>") || starts_with_ci(rest, "<br/>") ||
            starts_with_ci(rest, "<br />")) {
            const size_t close = m_s.find('>', m_i);
            if (close != std::string_view::npos) {
                push(InlineKind::LineBreak, "", m_i, close + 1);
                m_i = close + 1;
                return;
            }
        }
        if (m_opt.html && html()) return;
        text('<', m_i);
        ++m_i;
    }

    bool html() {
        const std::string_view rest = m_s.substr(m_i);
        if (starts_with(rest, "<!--")) {
            const size_t close = m_s.find("-->", m_i + 4);
            if (close == std::string_view::npos) return false;
            m_i = close + 3;
            return true;
        }
        if (starts_with_ci(rest, "<br>") || starts_with_ci(rest, "<br/>") ||
            starts_with_ci(rest, "<br />")) {
            const size_t close = m_s.find('>', m_i);
            push(InlineKind::LineBreak, "", m_i, close + 1);
            m_i = close + 1;
            return true;
        }
        struct Pair {
            std::string_view open, close;
            InlineKind kind;
        };
        static constexpr Pair kPairs[] = {
            {"<kbd>", "</kbd>", InlineKind::Kbd},
            {"<sup>", "</sup>", InlineKind::Superscript},
            {"<sub>", "</sub>", InlineKind::Subscript},
            {"<mark>", "</mark>", InlineKind::Highlight},
            {"<b>", "</b>", InlineKind::Strong},
            {"<strong>", "</strong>", InlineKind::Strong},
            {"<i>", "</i>", InlineKind::Emphasis},
            {"<em>", "</em>", InlineKind::Emphasis},
            {"<s>", "</s>", InlineKind::Strikethrough},
            {"<del>", "</del>", InlineKind::Strikethrough},
            {"<code>", "</code>", InlineKind::Code},
        };
        for (const Pair& p : kPairs) {
            if (!starts_with_ci(rest, p.open)) continue;
            const size_t body_b = m_i + p.open.size();
            size_t close = std::string_view::npos;
            for (size_t k = body_b; k + p.close.size() <= m_s.size(); ++k) {
                if (starts_with_ci(m_s.substr(k), p.close)) {
                    close = k;
                    break;
                }
            }
            if (close == std::string_view::npos) return false;
            const std::string_view body = m_s.substr(body_b, close - body_b);
            Inline n;
            n.kind = p.kind;
            if (p.kind == InlineKind::Kbd || p.kind == InlineKind::Code ||
                p.kind == InlineKind::Superscript || p.kind == InlineKind::Subscript) {
                n.text = std::string(body);
            } else if (m_depth < m_opt.max_inline_depth) {
                InlineContext sub = m_cx;
                sub.depth = m_depth + 1;
                sub.map_begin = m_map_begin + body_b;
                n.children = parse_inlines(body, m_base + uint32_t(body_b), sub);
            } else {
                n.kind = InlineKind::Html;
                n.text = std::string(m_s.substr(m_i, close + p.close.size() - m_i));
            }
            n.range = range(m_i, close + p.close.size());
            push(std::move(n));
            m_i = close + p.close.size();
            return true;
        }
        size_t j = m_i + 1;
        if (at(j) == '/') ++j;
        if (!((at(j) >= 'a' && at(j) <= 'z') || (at(j) >= 'A' && at(j) <= 'Z'))) return false;
        const size_t close = m_s.find('>', j);
        if (close == std::string_view::npos) return false;
        const size_t nl = m_s.find('\n', j);
        if (nl != std::string_view::npos && nl < close) return false;
        push(InlineKind::Html, std::string(m_s.substr(m_i, close + 1 - m_i)), m_i, close + 1);
        m_i = close + 1;
        return true;
    }

    bool math() {
        if (at(m_i + 1) == '$') {
            const size_t close = m_s.find("$$", m_i + 2);
            if (close == std::string_view::npos || close == m_i + 2) return false;
            push(InlineKind::Math, std::string(trim(m_s.substr(m_i + 2, close - m_i - 2))), m_i, close + 2);
            m_i = close + 2;
            return true;
        }
        const char first = at(m_i + 1);
        if (first == '\0' || is_space(first)) return false;
        for (size_t j = m_i + 1; j < m_s.size(); ++j) {
            const char ch = m_s[j];
            if (ch == '\\') {
                ++j;
                continue;
            }
            if (ch == '\n' && at(j + 1) == '\n') return false;
            if (ch != '$') continue;
            if (is_space(m_s[j - 1])) return false;
            if (at(j + 1) >= '0' && at(j + 1) <= '9') return false;
            push(InlineKind::Math, std::string(m_s.substr(m_i + 1, j - m_i - 1)), m_i, j + 1);
            m_i = j + 1;
            return true;
        }
        return false;
    }

    bool tag() {
        if (!word_boundary_before(m_i)) return false;
        size_t j = m_i + 1;
        bool non_digit = false;
        while (j < m_s.size()) {
            const unsigned char ch = static_cast<unsigned char>(m_s[j]);
            const bool ok = is_alnum(char(ch)) || ch == '_' || ch == '-' || ch == '/' || ch >= 0x80;
            if (!ok) break;
            if (!(ch >= '0' && ch <= '9')) non_digit = true;
            ++j;
        }
        if (j == m_i + 1 || !non_digit) return false;
        push(InlineKind::Tag, std::string(m_s.substr(m_i + 1, j - m_i - 1)), m_i, j);
        m_i = j;
        return true;
    }

    bool emoji() {
        size_t j = m_i + 1;
        while (j < m_s.size() && (is_alnum(m_s[j]) || m_s[j] == '_' || m_s[j] == '+' || m_s[j] == '-')) ++j;
        if (at(j) != ':' || j == m_i + 1) return false;
        const std::string_view name = m_s.substr(m_i + 1, j - m_i - 1);
        const char* e = emoji_for_extension(name, m_cx.extensions);
        if (!e) e = emoji_for(name);
        if (!e) return false;
        text(e, m_i);
        m_i = j + 1;
        return true;
    }

    void newline() {
        size_t spaces = 0;
        while (spaces < m_pending.size() && m_pending[m_pending.size() - 1 - spaces] == ' ') ++spaces;
        m_pending.resize(m_pending.size() - spaces);
        push(spaces >= 2 ? InlineKind::LineBreak : InlineKind::SoftBreak, "", m_i, m_i + 1);
        ++m_i;
        while (m_i < m_s.size() && (m_s[m_i] == ' ' || m_s[m_i] == '\t')) ++m_i;
    }

    bool bare_url() {
        if (!word_boundary_before(m_i)) return false;
        const std::string_view rest = m_s.substr(m_i);
        const bool www = starts_with_ci(rest, "www.");
        if (!www && !starts_with_ci(rest, "https://") && !starts_with_ci(rest, "http://")) return false;
        size_t j = m_i;
        while (j < m_s.size() && is_url_char(m_s[j])) ++j;
        while (j > m_i) {
            const char ch = m_s[j - 1];
            if (ch == '?' || ch == '!' || ch == '.' || ch == ',' || ch == ':' || ch == '*' ||
                ch == '_' || ch == '~' || ch == '\'' || ch == '"' || ch == ';') {
                --j;
                continue;
            }
            if (ch == ')') {
                int open = 0, closed = 0;
                for (size_t k = m_i; k < j; ++k) {
                    open += m_s[k] == '(';
                    closed += m_s[k] == ')';
                }
                if (closed > open) {
                    --j;
                    continue;
                }
            }
            break;
        }
        const size_t min_len = www ? 5 : 9;
        if (j - m_i < min_len) return false;
        const std::string url(m_s.substr(m_i, j - m_i));
        Inline n;
        n.kind = InlineKind::Link;
        n.href = www ? "http://" + url : url;
        Inline label;
        label.text = url;
        label.range = range(m_i, j);
        n.children.push_back(std::move(label));
        n.range = range(m_i, j);
        push(std::move(n));
        m_i = j;
        return true;
    }

    bool bare_email() {
        if (!word_boundary_before(m_i)) return false;
        if (m_i > 0 && is_email_local(m_s[m_i - 1])) return false;
        size_t j = m_i;
        while (j < m_s.size() && is_email_local(m_s[j])) ++j;
        if (j >= m_s.size() || m_s[j] != '@' || j == m_i) return false;
        const size_t at = j++;
        size_t domain_begin = j;
        bool dot = false;
        while (j < m_s.size() && (is_alnum(m_s[j]) || m_s[j] == '.' || m_s[j] == '-')) {
            if (m_s[j] == '.') dot = true;
            ++j;
        }
        while (j > domain_begin && (m_s[j - 1] == '.' || m_s[j - 1] == '-')) --j;
        if (!dot || j <= domain_begin || j <= at + 2) return false;
        if (m_s.rfind('.', j - 1) == std::string_view::npos ||
            j - 1 - m_s.rfind('.', j - 1) < 2) {
            // The final label must have at least two characters.
            const size_t last_dot = m_s.rfind('.', j - 1);
            if (last_dot == std::string_view::npos || last_dot < domain_begin ||
                j - last_dot - 1 < 2) return false;
        }
        const std::string email(m_s.substr(m_i, j - m_i));
        Inline n;
        n.kind = InlineKind::Link;
        n.href = "mailto:" + email;
        Inline label;
        label.text = email;
        label.range = range(m_i, j);
        n.children.push_back(std::move(label));
        n.range = range(m_i, j);
        push(std::move(n));
        m_i = j;
        return true;
    }

    void process_emphasis(size_t bottom) {
        size_t c = bottom;
        while (c < m_delims.size()) {
            if (!m_delims[c].can_close) {
                ++c;
                continue;
            }
            const char ch = m_delims[c].ch;
            long o = long(c) - 1;
            bool found = false;
            for (; o >= long(bottom); --o) {
                const Delim& op = m_delims[size_t(o)];
                const Delim& cl = m_delims[c];
                if (op.ch != ch || !op.can_open) continue;
                if (ch == '*' || ch == '_') {
                    if ((op.can_close || cl.can_open) && (op.orig + cl.orig) % 3 == 0 &&
                        !(op.orig % 3 == 0 && cl.orig % 3 == 0)) {
                        continue;
                    }
                } else if (op.count != cl.count) {
                    continue;
                }
                found = true;
                break;
            }
            if (!found) {
                if (!m_delims[c].can_open) {
                    m_delims.erase(m_delims.begin() + long(c));
                } else {
                    ++c;
                }
                continue;
            }
            Delim& op = m_delims[size_t(o)];
            Delim& cl = m_delims[c];
            int use = 1;
            InlineKind kind = InlineKind::Emphasis;
            if (ch == '~') {
                use = op.count;
                kind = InlineKind::Strikethrough;
            } else if (ch == '=') {
                use = 2;
                kind = InlineKind::Highlight;
            } else if (op.count >= 2 && cl.count >= 2) {
                use = 2;
                kind = InlineKind::Strong;
            }
            op.count -= use;
            op.node->text.resize(size_t(op.count));
            op.node->range.end -= uint32_t(use);
            cl.count -= use;
            cl.node->text.erase(0, size_t(use));
            cl.node->range.begin += uint32_t(use);

            Inline wrap;
            wrap.kind = kind;
            wrap.range = SourceRange{op.node->range.end, cl.node->range.begin};
            for (It it = std::next(op.node); it != cl.node;) {
                wrap.children.push_back(std::move(*it));
                it = m_items.erase(it);
            }
            m_items.insert(cl.node, std::move(wrap));
            m_delims.erase(m_delims.begin() + o + 1, m_delims.begin() + long(c));
            c = size_t(o) + 1;
            if (m_delims[size_t(o)].count == 0) {
                m_items.erase(m_delims[size_t(o)].node);
                m_delims.erase(m_delims.begin() + o);
                --c;
            }
            if (c < m_delims.size() && m_delims[c].count == 0) {
                m_items.erase(m_delims[c].node);
                m_delims.erase(m_delims.begin() + long(c));
            }
        }
        m_delims.erase(m_delims.begin() + long(std::min(bottom, m_delims.size())), m_delims.end());
    }
};

} // namespace

std::vector<Inline> parse_inlines(std::string_view text, uint32_t base, const InlineContext& cx) {
    if (cx.depth > (cx.options ? cx.options->max_inline_depth : 32)) {
        Inline raw;
        raw.kind = InlineKind::Text;
        raw.text = std::string(text);
        raw.range = {base, base + uint32_t(text.size())};
        return {std::move(raw)};
    }
    return Parser(text, base, cx).run();
}

std::string normalize_label(std::string_view label) {
    const std::string folded = unicode_casefold(trim(label));
    std::string out;
    bool space = false;
    for (char c : folded) {
        if (is_space(c)) {
            space = true;
            continue;
        }
        if (space && !out.empty()) out.push_back(' ');
        space = false;
        out.push_back(c);
    }
    return out;
}

std::string unescape(std::string_view s) {
    std::string out;
    out.reserve(s.size());
    for (size_t i = 0; i < s.size();) {
        if (s[i] == '\\' && i + 1 < s.size() && is_ascii_punct(s[i + 1])) {
            out.push_back(s[i + 1]);
            i += 2;
            continue;
        }
        if (s[i] == '&' && decode_entity(s, i, out)) continue;
        out.push_back(s[i]);
        ++i;
    }
    return out;
}

const char* emoji_for_extension(std::string_view name,
                                const std::vector<MarkdownExtension>* extensions) {
    if (!extensions) return nullptr;
    for (auto it = extensions->rbegin(); it != extensions->rend(); ++it) {
        const auto found = it->emoji.find(name);
        if (found != it->emoji.end()) return found->second.c_str();
    }
    return nullptr;
}

const char* emoji_for(std::string_view name) {
    size_t lo = 0, hi = kEmojiEntryCount;
    while (lo < hi) {
        const size_t mid = lo + (hi - lo) / 2;
        const int cmp = std::string_view(kEmojiEntries[mid].name).compare(name);
        if (cmp < 0) lo = mid + 1;
        else if (cmp > 0) hi = mid;
        else return kEmojiEntries[mid].value;
    }
    return nullptr;
}

} // namespace bamboo::markdown::detail
