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

#pragma once
#include <cstddef>
#include <cstdint>
#include <functional>
#include <map>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

// The markdown document model: what the parser produces and the renderer
// consumes. Plain data, no UI: a host can parse once, inspect or transform
// the tree (outline, search, export) and hand it to markdown::view.
namespace bamboo::markdown {

// Byte offsets into the source passed to parse(). Block ranges are exact;
// inline ranges are exact in top-level paragraphs, headings, tables and code
// fences. Inside containers (quotes, lists, footnotes) they are mapped back
// through the line model and stay exact whenever a line's prefix could be
// mapped byte-for-byte (including tabs).
struct SourceRange {
    uint32_t begin = 0;
    uint32_t end = 0;
};

enum class InlineKind : uint8_t {
    Text,
    Strong,
    Emphasis,
    Strikethrough,
    Highlight,   // ==text== (Obsidian), <mark>
    Code,        // `code`
    Link,        // [text](href "title"), <autolink>, bare URLs, reference links
    Image,       // ![alt](src "title"); `text` is the alt
    WikiLink,    // [[target#heading|alias]] (Obsidian); `href` is the target
    Embed,       // ![[target]] (Obsidian) or ![[image.png]] image embed
    Math,        // $tex$ / \(tex\) ; `text` is the TeX source
    Tag,         // #tag (Obsidian); `text` without the '#'
    FootnoteRef, // [^label] / ^[inline]; `text` is the label, `href` its number
    Kbd,         // <kbd>Ctrl</kbd>
    Html,        // other inline HTML, kept verbatim in `text`
    SoftBreak,   // a newline inside a paragraph
    LineBreak,   // a hard break (two spaces or a backslash before the newline)
    Superscript, // <sup>…</sup>
    Subscript,   // <sub>…</sub>
};

struct Inline {
    InlineKind kind = InlineKind::Text;
    std::string text{};
    std::string href{};
    std::string title{};
    std::vector<Inline> children{};
    SourceRange range{};
};

enum class BlockKind : uint8_t {
    Paragraph,
    Heading,       // level 1..6, `id` is its anchor slug
    ThematicBreak,
    CodeBlock,     // `info` = language, `text` = code (no trailing newline)
    MathBlock,     // $$ … $$; `text` = TeX source
    Quote,         // children
    Callout,       // > [!type]± title; `info` = type (lowercase), inlines = title
    List,          // children are ListItem; ordered/start/tight
    ListItem,      // children; task = -1 none, 0 open, 1 done
    Table,         // aligns + rows (rows[0] is the header); caption in `text`
    Html,          // raw HTML block in `text`
    Details,       // <details><summary>…</summary> … </details>: inlines = summary
    FootnoteDef,   // collected into Document::footnotes, not into blocks
    Frontmatter,   // YAML/TOML between delimiter lines; parsed into properties
    Container,     // ::: type title … ::: (Obsidian-style callout container)
    Definition,    // term / : definition (definition list)
    Toc,           // [TOC] / [[toc]] placeholder rendered as the document outline
};

enum class Align : uint8_t { None, Left, Center, Right };

struct TableCell {
    std::vector<Inline> content{};
    SourceRange range{};
    // Internal source mapping used while parsing; empty after parse().
    uint32_t content_offset = 0;
    std::vector<uint32_t> source_map{};
};

struct Block {
    BlockKind kind = BlockKind::Paragraph;
    SourceRange range{};
    int level = 0;
    std::vector<Inline> inlines{};
    std::vector<Block> children{};
    std::string text{};
    std::string info{};
    std::string id{};

    // Lists
    bool ordered = false;
    int start = 1;
    bool tight = true;
    char marker = '-';
    // List items: -1 no checkbox, 0 "[ ]", 1 "[x]". task_offset is the byte
    // offset of the character between the brackets (see toggle_task).
    int task = -1;
    uint32_t task_offset = 0;

    // Callouts and details: 0 not foldable, 1 open by default, -1 closed.
    int fold = 0;

    // Tables
    std::vector<Align> aligns{};
    std::vector<std::vector<TableCell>> rows{};
    std::string caption{};

    // Obsidian block id (^id) on paragraphs/lists/quotes/tables, or heading
    // attributes {#id}. Heading anchors keep `id`.
    std::string block_id{};
    // Extra classes from {.class} heading attributes or ::: containers.
    std::vector<std::string> classes{};

    // Stable identity for UI state (folds, tasks, copy feedback, editing)
    // computed from block content plus occurrence; not a source offset.
    uint64_t stable_id = 0;
    // Source offset where `text` / inlines begin (headings, callouts, ...).
    uint32_t content_offset = 0;
    // Internal byte-offset map used while parsing; empty after parse().
    std::vector<uint32_t> source_map{};
    // Nesting depth (lists: 1 = top-level list, 2 = nested, ...).
    int container_depth = 0;
};

struct Heading {
    int level = 1;
    std::string text{};
    std::string id{};
    SourceRange range{};
};

struct Footnote {
    std::string label{};
    int number = 0; // order of first reference, 1-based
    std::vector<Block> blocks{};
    SourceRange range{};
    std::vector<SourceRange> references{};
};

enum class PropertyType : uint8_t { String, Number, Boolean, Date, List, Object, Null };

struct Property {
    std::string key{};
    std::string value{}; // display form (kept in sync with Document::properties)
    PropertyType type = PropertyType::String;
    std::vector<std::string> list{};
    std::map<std::string, std::string, std::less<>> object{};
    std::vector<std::string> tags{};
    uint32_t offset = 0; // byte offset of the key in the source
};

struct Options {
    bool gfm = true;         // tables, task lists, ~~strike~~, autolinks, footnotes
    bool obsidian = true;    // [[wikilinks]], ![[embeds]], callouts, ==mark==, #tags, %%comments%%
    bool math = true;        // $inline$ and $$block$$
    bool frontmatter = true; // leading --- YAML --- or +++ TOML +++
    bool emoji = true;       // :shortcodes:
    bool html = true;        // <kbd>, <sup>, <sub>, <br>, <details>; other HTML kept raw
    // Nesting limit for quotes/lists/details/footnotes; deeper content is
    // kept as plain text (or raw HTML for details).
    int max_depth = 32;

    // Resource limits. All are enforced by the parser and fuzzing targets so
    // hostile or accidentally huge input cannot exhaust the UI thread.
    size_t max_input_bytes = 4u * 1024u * 1024u;
    size_t max_blocks = 100000;
    size_t max_inlines = 200000;
    int max_columns = 64;
    size_t max_table_rows = 50000;
    size_t max_frontmatter_bytes = 1024u * 1024u;
    int max_inline_depth = 32;
    int max_math_depth = 64;
    size_t max_footnotes = 4096;
    size_t max_references = 4096;

    // Obsidian/P2 syntax switches (data-driven; no document-specific rules).
    bool containers = true;          // ::: containers
    bool definitions = true;         // definition lists
    bool block_ids = true;           // trailing ^id
    bool heading_attributes = true;  // trailing {#id .class}
    bool inline_footnotes = true;    // ^[inline footnote]
    bool super_script = true;        // ^sup^ / ~sub~ (Obsidian)
    bool smart_punctuation = false;  // -- — … curly quotes
    bool email_autolinks = true;     // bare user@example.com
    bool toc = false;                // [TOC] / [[toc]] -> Toc block
};

struct Document {
    Options options{}; // options used to parse this document (used by reparse())
    std::vector<Block> blocks{};
    std::vector<Footnote> footnotes{};        // in reference order
    std::vector<std::pair<std::string, std::string>> properties{}; // frontmatter keys
    std::vector<Property> property_info{};    // typed view of properties
    std::map<std::string, std::pair<std::string, std::string>, std::less<>> references{}; // label -> (href, title)

    [[nodiscard]] std::vector<Heading> headings() const;
    [[nodiscard]] std::string plain_text() const;
    // Unique tags (without '#') in document order, and tag occurrence counts.
    [[nodiscard]] std::vector<std::string> tags() const;
    [[nodiscard]] std::map<std::string, int, std::less<>> tag_counts() const;
    [[nodiscard]] bool empty() const { return blocks.empty(); }
};

} // namespace bamboo::markdown
