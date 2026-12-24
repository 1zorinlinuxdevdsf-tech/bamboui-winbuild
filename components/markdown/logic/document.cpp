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

// Document utilities that need no UI: outline, plain text, slugs, task
// toggling, the parse cache shared by every view, stream repair and the
// incremental Stream.

#include "MarkdownLogic.hpp"

#include <bamboo/components/markdown/MarkdownApi.hpp>

#include <algorithm>
#include <list>
#include <mutex>
#include <unordered_map>

namespace bamboo::markdown {

namespace {

void plain_into(const std::vector<Inline>& inlines, std::string& out) {
    for (const Inline& n : inlines) {
        switch (n.kind) {
            case InlineKind::Text:
            case InlineKind::Code:
            case InlineKind::Kbd:
            case InlineKind::WikiLink:
            case InlineKind::Superscript:
            case InlineKind::Subscript:
                out += n.text;
                break;
            case InlineKind::Math: out += tex_to_unicode(n.text); break;
            case InlineKind::Tag: out += "#" + n.text; break;
            case InlineKind::Image: out += n.text; break;
            case InlineKind::Embed: out += n.href; break;
            case InlineKind::FootnoteRef: out += "[" + n.href + "]"; break;
            case InlineKind::SoftBreak: out += ' '; break;
            case InlineKind::LineBreak: out += '\n'; break;
            case InlineKind::Html: break;
            default: plain_into(n.children, out); break;
        }
    }
}

void plain_blocks(const std::vector<Block>& blocks, std::string& out) {
    for (const Block& b : blocks) {
        switch (b.kind) {
            case BlockKind::Paragraph:
            case BlockKind::Heading:
                plain_into(b.inlines, out);
                out += "\n\n";
                break;
            case BlockKind::CodeBlock:
                out += b.text + "\n\n";
                break;
            case BlockKind::MathBlock:
                out += tex_to_unicode(b.text) + "\n\n";
                break;
            case BlockKind::Callout:
            case BlockKind::Details:
                plain_into(b.inlines, out);
                out += "\n";
                plain_blocks(b.children, out);
                break;
            case BlockKind::Table:
                for (const auto& row : b.rows) {
                    for (size_t i = 0; i < row.size(); ++i) {
                        if (i) out += '\t';
                        plain_into(row[i].content, out);
                    }
                    out += '\n';
                }
                out += '\n';
                break;
            case BlockKind::ListItem:
                if (b.task >= 0) out += b.task ? "[x] " : "[ ] ";
                plain_blocks(b.children, out);
                break;
            case BlockKind::Html:
            case BlockKind::Frontmatter:
            case BlockKind::ThematicBreak:
                break;
            default: plain_blocks(b.children, out); break;
        }
    }
}

void headings_into(const std::vector<Block>& blocks, std::vector<Heading>& out) {
    for (const Block& b : blocks) {
        if (b.kind == BlockKind::Heading) {
            out.push_back(Heading{b.level, plain_text(b.inlines), b.id, b.range});
        }
        headings_into(b.children, out);
    }
}

void walk_into(const std::vector<Block>& blocks, int depth,
               const std::function<void(const Block&, int)>& visit) {
    for (const Block& b : blocks) {
        visit(b, depth);
        walk_into(b.children, depth + 1, visit);
    }
}

uint64_t fnv(std::string_view s, uint64_t h = 0xCBF29CE484222325ull) {
    for (char c : s) {
        h ^= uint8_t(c);
        h *= 0x100000001B3ull;
    }
    return h;
}

uint64_t options_bits(const Options& o) {
    return uint64_t(o.gfm) | uint64_t(o.obsidian) << 1 | uint64_t(o.math) << 2 |
           uint64_t(o.frontmatter) << 3 | uint64_t(o.emoji) << 4 | uint64_t(o.html) << 5 |
           uint64_t(uint32_t(o.max_depth)) << 8;
}

} // namespace

std::vector<Heading> Document::headings() const {
    std::vector<Heading> out;
    headings_into(blocks, out);
    return out;
}

std::string Document::plain_text() const {
    std::string out;
    plain_blocks(blocks, out);
    while (!out.empty() && out.back() == '\n') out.pop_back();
    return out;
}

std::string plain_text(const std::vector<Inline>& inlines) {
    std::string out;
    plain_into(inlines, out);
    return out;
}

void walk(const Document& doc, const std::function<void(const Block&, int)>& visit) {
    walk_into(doc.blocks, 0, visit);
}

std::string slug(std::string_view text) {
    std::string out;
    bool dash = false;
    for (size_t i = 0; i < text.size(); ++i) {
        const unsigned char c = static_cast<unsigned char>(text[i]);
        if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9')) {
            out.push_back(char(c));
            dash = false;
        } else if (c >= 'A' && c <= 'Z') {
            out.push_back(char(c - 'A' + 'a'));
            dash = false;
        } else if (c >= 0x80) {
            out.push_back(char(c)); // keep non-ASCII letters (GitHub does)
            dash = false;
        } else if ((c == ' ' || c == '-' || c == '_') && !out.empty() && !dash) {
            out.push_back(c == '_' ? '_' : '-');
            dash = c != '_';
        }
    }
    while (!out.empty() && out.back() == '-') out.pop_back();
    return out;
}

bool toggle_task(std::string& source, uint32_t offset, bool checked) {
    if (offset >= source.size()) return false;
    char& c = source[offset];
    if (c != ' ' && c != 'x' && c != 'X') return false;
    if (offset == 0 || source[offset - 1] != '[' || offset + 1 >= source.size() || source[offset + 1] != ']') return false;
    c = checked ? 'x' : ' ';
    return true;
}

std::shared_ptr<const Document> parse_cached(std::string_view source, const Options& options) {
    struct Entry {
        std::string source;
        uint64_t bits;
        std::shared_ptr<const Document> doc;
    };
    static std::mutex mutex;
    static std::list<Entry> lru;
    static std::unordered_map<uint64_t, std::list<Entry>::iterator> index;
    constexpr size_t kMax = 48;
    const uint64_t bits = options_bits(options);
    const uint64_t key = fnv(source, bits * 0x9E3779B97F4A7C15ull + 0xCBF29CE484222325ull);
    std::lock_guard<std::mutex> lock(mutex);
    if (auto it = index.find(key); it != index.end()) {
        if (it->second->bits == bits && it->second->source == source) {
            lru.splice(lru.begin(), lru, it->second);
            return it->second->doc;
        }
        lru.erase(it->second);
        index.erase(it);
    }
    auto doc = std::make_shared<const Document>(parse(source, options));
    lru.push_front(Entry{std::string(source), bits, doc});
    index[key] = lru.begin();
    while (lru.size() > kMax) {
        const Entry& last = lru.back();
        index.erase(fnv(last.source, last.bits * 0x9E3779B97F4A7C15ull + 0xCBF29CE484222325ull));
        lru.pop_back();
    }
    return doc;
}

std::string repair_stream(std::string_view source) {
    std::string out(source);
    // Inside an open fence nothing needs repair: the code block runs to EOF.
    bool fence = false;
    size_t last_para = 0;
    for (size_t i = 0; i < source.size();) {
        size_t e = source.find('\n', i);
        if (e == std::string_view::npos) e = source.size();
        const std::string_view line = detail_trim_left(source.substr(i, e - i));
        if (line.substr(0, 3) == "```" || line.substr(0, 3) == "~~~") fence = !fence;
        if (line.empty()) last_para = e;
        i = e + 1;
    }
    if (fence) return out;

    // A mark that was just opened ("text **") has nothing to wrap yet: drop
    // it instead of closing it into an empty "****".
    size_t end = out.size();
    while (end > last_para && (out[end - 1] == '*' || out[end - 1] == '_' || out[end - 1] == '~' ||
                               out[end - 1] == '=' || out[end - 1] == '`' || out[end - 1] == '$')) {
        --end;
    }
    if (end < out.size() && (end == 0 || out[end - 1] == ' ' || out[end - 1] == '\n')) out.resize(end);

    const std::string_view tail = std::string_view(out).substr(std::min(last_para, out.size()));
    int ticks = 0, stars2 = 0, stars1 = 0, under2 = 0, tildes = 0, equals = 0, dollars = 0;
    bool in_code = false;
    for (size_t i = 0; i < tail.size(); ++i) {
        const char c = tail[i];
        if (c == '\\') {
            ++i;
            continue;
        }
        if (c == '`') {
            in_code = !in_code;
            ++ticks;
            continue;
        }
        if (in_code) continue;
        const bool line_start = i == 0 || tail[i - 1] == '\n';
        const bool pair = i + 1 < tail.size() && tail[i + 1] == c;
        if (c == '*') {
            if (pair) {
                ++stars2;
                ++i;
            } else if (!(line_start && i + 1 < tail.size() && tail[i + 1] == ' ')) {
                ++stars1; // "* item" at a line start is a bullet, not a mark
            }
        } else if (c == '_' && pair) {
            ++under2;
            ++i;
        } else if (c == '~' && pair) {
            ++tildes;
            ++i;
        } else if (c == '=' && pair) {
            ++equals;
            ++i;
        } else if (c == '$') {
            ++dollars;
        }
    }
    if (ticks % 2) out += "`";
    if (dollars % 2) out += "$";
    if (stars1 % 2) out += "*";
    if (stars2 % 2) out += "**";
    if (under2 % 2) out += "__";
    if (tildes % 2) out += "~~";
    if (equals % 2) out += "==";
    // "[label](partial-url" -> close the destination.
    const size_t open = out.rfind("](");
    if (open != std::string::npos && open >= last_para && out.find(')', open) == std::string::npos &&
        out.find('\n', open) == std::string::npos) {
        out += ")";
    }
    return out;
}

Stream::Stream(Options options) : m_options(options), m_doc(std::make_shared<Document>()) {}

void Stream::reset(std::string_view source) {
    m_source.assign(source);
    m_stable_blocks = 0;
    m_tail_begin = 0;
    m_doc = std::make_shared<Document>();
    reparse_tail();
}

void Stream::append(std::string_view chunk) {
    m_source.append(chunk);
    reparse_tail();
}

void Stream::reparse_tail() {
    // Footnotes and reference definitions reach across blocks: with them in
    // play the whole document is parsed again (still fast for chat-sized text).
    const bool global = m_source.find("[^") != std::string::npos || m_source.find("]:") != std::string::npos;
    if (global || m_stable_blocks == 0) {
        auto doc = std::make_shared<Document>(parse(repair_stream(m_source), m_options));
        m_doc = doc;
    } else {
        Document tail = parse(repair_stream(std::string_view(m_source).substr(m_tail_begin)), m_options);
        auto doc = std::make_shared<Document>();
        doc->properties = m_doc->properties;
        doc->references = m_doc->references;
        doc->blocks.assign(m_doc->blocks.begin(), m_doc->blocks.begin() + long(m_stable_blocks));
        detail::shift_ranges(tail.blocks, m_tail_begin);
        for (Block& b : tail.blocks) doc->blocks.push_back(std::move(b));
        m_doc = doc;
    }
    // Everything but the last top-level block is settled.
    if (m_doc->blocks.size() >= 2) {
        m_stable_blocks = m_doc->blocks.size() - 1;
        m_tail_begin = m_doc->blocks.back().range.begin;
    }
}

} // namespace bamboo::markdown