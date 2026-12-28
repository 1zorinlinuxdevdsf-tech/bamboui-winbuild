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

// Document utilities that need no UI: outline, plain text, tags, slugs, task
// toggling and the parse cache shared by every view. Streaming/edit helpers
// live in streaming.cpp; serializers and search live in export.cpp.

#include "MarkdownLogic.hpp"

#include <bamboo/components/markdown/MarkdownApi.hpp>

#include "../syntax/syntax_internal.hpp"
#include "../syntax/unicode.hpp"

#include <algorithm>
#include <list>
#include <mutex>
#include <unordered_map>

namespace bamboo::markdown {

namespace {

using detail::decode_utf8;
using detail::append_utf8;
using detail::unicode_is_space;
using detail::unicode_is_word;
using detail::unicode_lower;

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

std::string strip_html_tags(std::string_view html) {
    std::string out;
    out.reserve(html.size());
    bool tag = false;
    for (char c : html) {
        if (c == '<') {
            tag = true;
            continue;
        }
        if (tag) {
            if (c == '>') tag = false;
            continue;
        }
        out.push_back(c);
    }
    // Collapse runs of whitespace for readable plain text.
    std::string clean;
    bool space = false;
    for (char c : out) {
        if (c == ' ' || c == '\n' || c == '\t' || c == '\r') {
            space = true;
            continue;
        }
        if (space && !clean.empty()) clean.push_back(' ');
        space = false;
        clean.push_back(c);
    }
    return clean;
}

void plain_block(const Block& b, std::string& out);

void plain_blocks(const std::vector<Block>& blocks, std::string& out) {
    for (const Block& b : blocks) plain_block(b, out);
}

void plain_block(const Block& b, std::string& out) {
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
        case BlockKind::Container:
            if (!b.text.empty()) {
                plain_into(b.inlines, out);
                out += "\n";
            }
            plain_blocks(b.children, out);
            break;
        case BlockKind::Definition:
            plain_into(b.inlines, out);
            out += ": ";
            plain_blocks(b.children, out);
            break;
        case BlockKind::Table:
            if (!b.caption.empty()) {
                out += b.caption;
                out += "\n";
            }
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
            out += strip_html_tags(b.text);
            out += "\n\n";
            break;
        case BlockKind::Toc:
            out += "[TOC]\n\n";
            break;
        case BlockKind::Quote:
            plain_blocks(b.children, out);
            break;
        case BlockKind::List:
            plain_blocks(b.children, out);
            break;
        case BlockKind::Frontmatter:
        case BlockKind::FootnoteDef:
        case BlockKind::ThematicBreak:
            break;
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

void tags_in_inlines(const std::vector<Inline>& inlines, std::vector<std::string>& tags,
                     std::map<std::string, int, std::less<>>& counts) {
    for (const Inline& n : inlines) {
        if (n.kind == InlineKind::Tag) {
            if (!counts.count(n.text)) tags.push_back(n.text);
            counts[n.text]++;
        }
        tags_in_inlines(n.children, tags, counts);
    }
}

void tags_in_blocks(const std::vector<Block>& blocks, std::vector<std::string>& tags,
                    std::map<std::string, int, std::less<>>& counts) {
    for (const Block& b : blocks) {
        tags_in_inlines(b.inlines, tags, counts);
        for (const auto& row : b.rows) {
            for (const TableCell& cell : row) tags_in_inlines(cell.content, tags, counts);
        }
        tags_in_blocks(b.children, tags, counts);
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
    uint64_t bits = uint64_t(o.gfm) | uint64_t(o.obsidian) << 1 | uint64_t(o.math) << 2 |
                    uint64_t(o.frontmatter) << 3 | uint64_t(o.emoji) << 4 | uint64_t(o.html) << 5 |
                    uint64_t(o.containers) << 6 | uint64_t(o.definitions) << 7 |
                    uint64_t(o.block_ids) << 8 | uint64_t(o.heading_attributes) << 9 |
                    uint64_t(o.inline_footnotes) << 10 | uint64_t(o.super_script) << 11 |
                    uint64_t(o.smart_punctuation) << 12 | uint64_t(o.email_autolinks) << 13 |
                    uint64_t(o.toc) << 14;
    bits ^= uint64_t(uint32_t(o.max_depth)) * 0x9E3779B97F4A7C15ull;
    bits ^= uint64_t(o.max_input_bytes) * 0xBF58476D1CE4E5B9ull;
    bits ^= uint64_t(o.max_blocks) * 0x94D049BB133111EBull;
    bits ^= uint64_t(o.max_inlines) * 0xD6E8FEB86659FD93ull;
    bits ^= uint64_t(o.max_columns) << 32;
    return bits;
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
    if (!footnotes.empty()) {
        out += "\nFootnotes\n";
        for (const Footnote& fn : footnotes) {
            out += "[" + std::to_string(fn.number) + "] ";
            plain_blocks(fn.blocks, out);
        }
    }
    size_t e = out.size();
    while (e > 0 && out[e - 1] == '\n') --e;
    out.resize(e);
    return out;
}

std::vector<std::string> Document::tags() const {
    std::vector<std::string> tags;
    std::map<std::string, int, std::less<>> counts;
    tags_in_blocks(blocks, tags, counts);
    for (const Property& prop : property_info) {
        if (prop.key == "tags" || prop.key == "tag") {
            for (const std::string& tag : prop.tags) {
                if (!counts.count(tag)) {
                    tags.push_back(tag);
                    counts[tag] = 0;
                }
            }
        }
    }
    return tags;
}

std::map<std::string, int, std::less<>> Document::tag_counts() const {
    std::vector<std::string> tags;
    std::map<std::string, int, std::less<>> counts;
    tags_in_blocks(blocks, tags, counts);
    return counts;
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
    for (size_t i = 0; i < text.size();) {
        const detail::Utf8Char c = decode_utf8(text, i);
        if (!c.valid) {
            i += 1;
            continue;
        }
        i += c.len;
        if (c.cp == ' ' || c.cp == '\t' || c.cp == '\n' || unicode_is_space(c.cp) || c.cp == '-') {
            if (!out.empty() && !dash) {
                out.push_back('-');
                dash = true;
            }
            continue;
        }
        if (c.cp == '_') {
            out.push_back('_');
            dash = false;
            continue;
        }
        if (unicode_is_word(c.cp)) {
            const std::string lowered = unicode_lower(text.substr(i - c.len, c.len));
            out += lowered.empty() ? std::string(text.substr(i - c.len, c.len)) : lowered;
            dash = false;
        }
    }
    while (!out.empty() && out.back() == '-') out.pop_back();
    return out;
}

bool toggle_task(std::string& source, uint32_t offset, bool checked) {
    if (offset >= source.size()) return false;
    char& c = source[offset];
    if (c != ' ' && c != 'x' && c != 'X') return false;
    if (offset == 0 || source[offset - 1] != '[' || offset + 1 >= source.size() ||
        source[offset + 1] != ']') return false;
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
    const uint64_t bits = options_bits(options) ^
                          (detail::extension_generation() * 0xD6E8FEB86659FD93ull);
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

} // namespace bamboo::markdown
