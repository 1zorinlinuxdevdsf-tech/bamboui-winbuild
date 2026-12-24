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
// inline ranges are exact in top-level paragraphs and headings and
// approximate inside containers (quotes, lists), where prefixes are stripped.
struct SourceRange {
    uint32_t begin = 0;
    uint32_t end = 0;
};

enum class InlineKind : uint8_t {
    Text,
    Strong,
    Emphasis,
    Strikethrough,
    Highlight,   // ==text== (Obsidian)
    Code,        // `code`
    Link,        // [text](href "title"), <autolink>, bare URLs, reference links
    Image,       // ![alt](src "title"); `text` is the alt
    WikiLink,    // [[target#heading|alias]] (Obsidian); `href` is the target
    Embed,       // ![[target]] (Obsidian)
    Math,        // $tex$ ; `text` is the TeX source
    Tag,         // #tag (Obsidian); `text` without the '#'
    FootnoteRef, // [^label]; `text` is the label, `href` its number as text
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
    MathBlock,     // $$ … $$ ; `text` = TeX source
    Quote,         // children
    Callout,       // > [!type]± title ; `info` = type (lowercase), inlines = title
    List,          // children are ListItem; ordered/start/tight
    ListItem,      // children; task = -1 none, 0 open, 1 done
    Table,         // aligns + rows (rows[0] is the header)
    Html,          // raw HTML block in `text`
    Details,       // <details><summary>…</summary> … </details>: inlines = summary
    FootnoteDef,   // collected into Document::footnotes, not into blocks
    Frontmatter,   // YAML between --- lines; also parsed into Document::properties
};

enum class Align : uint8_t { None, Left, Center, Right };

struct TableCell {
    std::vector<Inline> content{};
    SourceRange range{};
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
};

struct Options {
    bool gfm = true;         // tables, task lists, ~~strike~~, autolinks, footnotes
    bool obsidian = true;    // [[wikilinks]], ![[embeds]], callouts, ==mark==, #tags, %%comments%%
    bool math = true;        // $inline$ and $$block$$
    bool frontmatter = true; // leading --- YAML ---
    bool emoji = true;       // :shortcodes:
    bool html = true;        // <kbd>, <sup>, <sub>, <br>, <details>; other HTML kept raw
    // Nesting limit for quotes/lists; deeper content is kept as plain text.
    int max_depth = 32;
};

struct Document {
    std::vector<Block> blocks{};
    std::vector<Footnote> footnotes{};        // in reference order
    std::vector<std::pair<std::string, std::string>> properties{}; // frontmatter keys
    std::map<std::string, std::pair<std::string, std::string>, std::less<>> references{}; // label -> (href, title)

    [[nodiscard]] std::vector<Heading> headings() const;
    [[nodiscard]] std::string plain_text() const;
    [[nodiscard]] bool empty() const { return blocks.empty(); }
};

} // namespace bamboo::markdown