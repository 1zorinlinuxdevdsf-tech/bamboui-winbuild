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

// Self-contained CommonMark/GFM/Obsidian conformance corpus. Checks are
// AST/HTML independent (block/inline kinds, plain text, ranges, serializer
// invariants) so the suite stays meaningful without network fixtures.

#include "markdown_test_util.hpp"

#include <bamboo/components/markdown/MarkdownApi.hpp>
#include <bamboo/components/text/TextMarkdown.hpp>

#include <algorithm>
#include <string>
#include <vector>

namespace {

using namespace bamboo;
using namespace bamboo::markdown;
using mdtest::check;
using mdtest::contains;

struct Case {
    const char* name;
    const char* source;
    std::vector<BlockKind> blocks;
    std::vector<InlineKind> inlines;
    const char* plain_contains;
    const char* html_contains;
    const char* md_contains;
};

void collect_inline_kinds(const std::vector<Inline>& inlines, std::vector<InlineKind>& out) {
    for (const Inline& n : inlines) {
        out.push_back(n.kind);
        collect_inline_kinds(n.children, out);
    }
}

bool check_ranges_blocks(const std::vector<Block>& blocks, size_t source_size) {
    for (const Block& b : blocks) {
        if (b.range.begin > b.range.end || b.range.end > source_size) return false;
        for (const Inline& in : b.inlines) {
            if (in.range.begin > in.range.end || in.range.end > source_size) return false;
        }
        for (const auto& row : b.rows) {
            for (const TableCell& cell : row) {
                if (cell.range.begin > cell.range.end || cell.range.end > source_size) return false;
                for (const Inline& in : cell.content) {
                    if (in.range.begin > in.range.end || in.range.end > source_size) return false;
                }
            }
        }
        if (!check_ranges_blocks(b.children, source_size)) return false;
    }
    return true;
}

bool has_kind(const std::vector<InlineKind>& kinds, InlineKind k) {
    return std::find(kinds.begin(), kinds.end(), k) != kinds.end();
}

int block_tree_depth(const std::vector<Block>& blocks) {
    int max_d = 0;
    for (const Block& b : blocks) {
        max_d = std::max(max_d, 1 + block_tree_depth(b.children));
    }
    return max_d;
}

} // namespace

int main() {
    using namespace bamboo::markdown;
    const std::vector<Case> cases = {
        {"atx-headings", "# A\n\n## B\n\n###### C\n",
         {BlockKind::Heading, BlockKind::Heading, BlockKind::Heading}, {},
         "A", "<h1 id=\"a\">A</h1>", "# A"},
        {"atx-needs-space", "#hashtag\n", {BlockKind::Paragraph}, {InlineKind::Tag},
         "#hashtag", "<p>", "#hashtag"},
        {"atx-closing", "## Title ##\n", {BlockKind::Heading}, {}, "Title", "<h2", "## Title"},
        {"setext", "Title\n===\n\nSub\n---\n",
         {BlockKind::Heading, BlockKind::Heading}, {}, "Title", "<h1", "Title"},
        {"thematic", "***\n\n---\n\n___\n",
         {BlockKind::ThematicBreak, BlockKind::ThematicBreak, BlockKind::ThematicBreak}, {},
         "", "<hr>", "---"},
        {"indented-code", "    int x;\n\n", {BlockKind::CodeBlock}, {}, "int x;", "<pre>", "\140\140\140"},
        {"fenced-code", "\140\140\140python\nprint(1)\n\140\140\140\n", {BlockKind::CodeBlock}, {},
         "print(1)", "language-python", "\140\140\140python"},
        {"fenced-tilde", "~~~\nx\n~~~\n", {BlockKind::CodeBlock}, {}, "x", "<pre>", "x"},
        {"fenced-unclosed", "\140\140\140\nx", {BlockKind::CodeBlock}, {}, "x", "<pre>", "\140\140\140"},
        {"blockquote", "> A\n>> B\n", {BlockKind::Quote}, {InlineKind::Text}, "A", "<blockquote>", "> A"},
        {"quote-lazy", "> a\nb\n", {BlockKind::Quote}, {InlineKind::Text}, "a b", "<blockquote>", "> a"},
        {"bullet-list", "- a\n- b\n", {BlockKind::List}, {}, "a", "<ul>", "- a"},
        {"ordered-list-start", "3. a\n4. b\n", {BlockKind::List}, {}, "a", "<ol start=\"3\">", "3. a"},
        {"nested-list", "- a\n  - b\n", {BlockKind::List}, {}, "a", "<ul>", "- b"},
        {"task-list", "- [ ] a\n- [x] b\n", {BlockKind::List}, {},
         "[ ] a", "type=\"checkbox\"", "- [ ] a"},
        {"table", "| a | b |\n| :-- | --: |\n| 1 | 2 |\n", {BlockKind::Table}, {},
         "1\t2", "<table>", "| a | b |"},
        {"html-block", "<div>hi</div>\n", {BlockKind::Html}, {}, "hi", "&lt;div&gt;", "<div>"},
        {"html-comment", "<!-- c -->\n", {BlockKind::Html}, {}, "", "&lt;!-- c --&gt;", "<!-- c -->"},
        {"emphasis-mix", "**bold** *em* ***both*** ~~del~~\n", {BlockKind::Paragraph},
         {InlineKind::Strong, InlineKind::Emphasis, InlineKind::Strikethrough}, "bold em both del",
         "<strong>", "**bold**"},
        {"escapes", "\\*not\\*\n", {BlockKind::Paragraph}, {InlineKind::Text}, "*not*", "<p>", "*not*"},
        {"intraword-underscore", "foo_bar_baz\n", {BlockKind::Paragraph}, {InlineKind::Text},
         "foo_bar_baz", "<p>foo_bar_baz</p>", "foo_bar_baz"},
        {"code-span", "\140\140 \140a\140 \140\140\n", {BlockKind::Paragraph}, {InlineKind::Code}, "\140a\140",
         "<code>", "\140\140 \140a\140 \140\140"},
        {"link-title", "[x](https://e \"T\")\n", {BlockKind::Paragraph}, {InlineKind::Link},
         "x", "title=\"T\"", "[x](https://e"},
        {"reference-link", "[x][r]\n\n[r]: https://r \"Title\"\n", {BlockKind::Paragraph},
         {InlineKind::Link}, "x", "href=\"https://r\"", "[x](https://r"},
        {"image", "![alt](img.png \"Title\")\n", {BlockKind::Paragraph}, {InlineKind::Image},
         "alt", "<img", "![alt](img.png"},
        {"autolink", "<https://a.b> <me@example.com>\n", {BlockKind::Paragraph},
         {InlineKind::Link}, "https://a.b me@example.com", "mailto:me@example.com", "https://a.b"},
        {"bare-url", "see https://example.com/path.\n", {BlockKind::Paragraph},
         {InlineKind::Link}, "see https://example.com/path.", "href=\"https://example.com/path\"", "https://example.com/path"},
        {"hard-break", "a  \nb\n", {BlockKind::Paragraph}, {InlineKind::LineBreak},
         "a\nb", "<br>", "a  \nb"},
        {"soft-break", "a\nb\n", {BlockKind::Paragraph}, {InlineKind::SoftBreak},
         "a b", "<p>a\nb</p>", "a\nb"},
        {"entities", "&amp; &copy; &#65;\n", {BlockKind::Paragraph}, {InlineKind::Text},
         "& © A", "&amp; © A", "& © A"},
        {"inline-html", "a <span class=x>b</span>\n", {BlockKind::Paragraph},
         {InlineKind::Html}, "a b", "&lt;span", "<span"},
        {"strikethrough", "~~old~~\n", {BlockKind::Paragraph}, {InlineKind::Strikethrough},
         "old", "<del>old</del>", "~~old~~"},
        {"footnote", "a[^x]\n\n[^x]: body\n", {BlockKind::Paragraph}, {InlineKind::FootnoteRef},
         "Footnotes", "class=\"footnotes\"", "[^x]:"},
        {"inline-footnote", "a ^[note]\n", {BlockKind::Paragraph}, {InlineKind::FootnoteRef},
         "Footnotes", "note", "[^inline-1]"},
        {"wikilink", "[[Note#H|Alias]]\n", {BlockKind::Paragraph}, {InlineKind::WikiLink},
         "Alias", "wikilink", "[[Note#H|Alias]]"},
        {"wikilink-show", "[[Note#H]]\n", {BlockKind::Paragraph}, {InlineKind::WikiLink},
         "Note › H", "wikilink", "[[Note#H]]"},
        {"embed", "![[Note]]\n", {BlockKind::Paragraph}, {InlineKind::Embed},
         "Note", "embed", "![[Note]]"},
        {"highlight", "==mark==\n", {BlockKind::Paragraph}, {InlineKind::Highlight},
         "mark", "<mark>mark</mark>", "==mark=="},
        {"tag", "a #tag\n", {BlockKind::Paragraph}, {InlineKind::Tag},
         "a #tag", "class=\"tag\"", "#tag"},
        {"comment", "a %%hidden%% b\n", {BlockKind::Paragraph}, {InlineKind::Text},
         "a  b", "<p>", "a"},
        {"callout", "> [!tip]+ T\n> b\n", {BlockKind::Callout}, {},
         "T", "callout-tip", "[!tip]+"},
        {"math-inline", "$x^2$\n", {BlockKind::Paragraph}, {InlineKind::Math},
         "x²", "class=\"math\"", "$x^2$"},
        {"math-block", "$$\na^2\n$$\n", {BlockKind::MathBlock}, {},
         "a²", "math-block", "$$"},
        {"frontmatter", "---\na: 1\n---\nBody\n", {BlockKind::Frontmatter, BlockKind::Paragraph},
         {}, "Body", "<p>Body</p>", "a: 1"},
        {"details", "<details open><summary>S</summary>B</details>\n", {BlockKind::Details},
         {}, "S", "<details open>", "<details"},
        {"container", "::: warning T\nB\n:::\n", {BlockKind::Container}, {}, "T",
         "container-warning", "::: warning"},
        {"definition", "Term\n: Def\n", {BlockKind::Definition}, {}, "Term: Def", "<dl>", "Term"},
        {"block-id", "x ^id\n", {BlockKind::Paragraph}, {}, "x", "<p>x</p>", "x"},
        {"heading-attrs", "# H {#i .c}\n", {BlockKind::Heading}, {}, "H", "id=\"i\"", "# H"},
    };

    for (const Case& c : cases) {
        Document doc = parse(c.source);
        std::vector<BlockKind> top;
        for (const Block& b : doc.blocks) top.push_back(b.kind);
        if (top != c.blocks) {
            check(false, c.name);
            std::printf("  block kinds mismatch for %s (got %zu)\n", c.name, top.size());
            continue;
        }
        std::vector<InlineKind> inline_kinds;
        std::function<void(const std::vector<Block>&)> walk_inlines =
            [&](const std::vector<Block>& blocks) {
                for (const Block& b : blocks) {
                    collect_inline_kinds(b.inlines, inline_kinds);
                    for (const auto& row : b.rows) {
                        for (const TableCell& cell : row) {
                            collect_inline_kinds(cell.content, inline_kinds);
                        }
                    }
                    walk_inlines(b.children);
                }
            };
        walk_inlines(doc.blocks);
        for (InlineKind need : c.inlines) {
            if (!has_kind(inline_kinds, need)) {
                check(false, c.name);
                std::printf("  missing inline kind %d for %s\n", int(need), c.name);
            }
        }
        const std::string plain = doc.plain_text();
        if (!contains(plain, c.plain_contains)) {
            check(false, c.name);
            std::printf("  plain mismatch for %s: [%s] missing [%s]\n", c.name, plain.c_str(),
                        c.plain_contains);
        }
        const std::string html = to_html(doc);
        if (!contains(html, c.html_contains)) {
            check(false, c.name);
            std::printf("  html mismatch for %s: [%s] missing [%s]\n", c.name, html.c_str(),
                        c.html_contains);
        }
        const std::string md = to_markdown(doc);
        if (!contains(md, c.md_contains)) {
            check(false, c.name);
            std::printf("  markdown mismatch for %s: [%s] missing [%s]\n", c.name, md.c_str(),
                        c.md_contains);
        }
        check(check_ranges_blocks(doc.blocks, std::string_view(c.source).size()),
              "block/inline ranges are inside the source");
        for (const Footnote& fn : doc.footnotes) {
            check(check_ranges_blocks(fn.blocks, std::string_view(c.source).size()),
                  "footnote ranges are inside the source");
        }
        if (!doc.empty()) {
            check(!to_markdown(doc).empty() || !doc.properties.empty(),
                  "to_markdown non-empty for non-empty document");
        }
    }

    {
        Options opt;
        opt.gfm = false;
        Document d = parse("~~x~~ | a | b |\n| - | - |\n\n- [ ] t\n", opt);
        std::vector<InlineKind> inl;
        for (const Block& b : d.blocks) collect_inline_kinds(b.inlines, inl);
        check(!has_kind(inl, InlineKind::Strikethrough), "gfm=false disables strikethrough");
        bool task = false;
        std::function<void(const std::vector<Block>&)> scan = [&](const std::vector<Block>& bs) {
            for (const Block& b : bs) {
                if (b.task >= 0) task = true;
                scan(b.children);
            }
        };
        scan(d.blocks);
        check(!task, "gfm=false disables task list checkboxes");
    }
    {
        Options opt;
        opt.obsidian = false;
        Document d = parse("[[Note]] ==x== #tag $y$\n", opt);
        std::vector<InlineKind> inl;
        for (const Block& b : d.blocks) collect_inline_kinds(b.inlines, inl);
        check(!has_kind(inl, InlineKind::WikiLink) && !has_kind(inl, InlineKind::Highlight) &&
                  !has_kind(inl, InlineKind::Tag),
              "obsidian=false disables Obsidian inline syntax");
    }
    {
        Options opt;
        opt.math = false;
        Document d = parse("$x^2$\n\n$$\ny\n$$\n", opt);
        bool any_math = false;
        std::function<void(const std::vector<Block>&)> smath = [&](const std::vector<Block>& bs) {
            for (const Block& b : bs) {
                if (b.kind == BlockKind::MathBlock) any_math = true;
                for (const Inline& in : b.inlines) if (in.kind == InlineKind::Math) any_math = true;
                smath(b.children);
            }
        };
        smath(d.blocks);
        check(!any_math, "math=false disables math blocks/inlines");
    }
    {
        Options opt;
        opt.frontmatter = false;
        Document d = parse("---\na: 1\n---\n", opt);
        check(!d.blocks.empty() && d.blocks[0].kind != BlockKind::Frontmatter,
              "frontmatter=false leaves delimiters as normal blocks");
    }
    {
        Options opt;
        opt.emoji = false;
        Document d = parse(":rocket:", opt);
        check(!d.blocks.empty() && plain_text(d.blocks[0].inlines) == ":rocket:",
              "emoji=false keeps shortcode literal");
    }
    {
        Options opt;
        opt.html = false;
        Document d = parse("a <mark>x</mark>", opt);
        check(plain_text(d.blocks.empty() ? std::vector<Inline>{} : d.blocks[0].inlines) ==
                  "a <mark>x</mark>",
              "html=false keeps inline tags literal");
    }
    {
        Options opt;
        opt.smart_punctuation = true;
        Document d = parse("a -- b ... \"q\"", opt);
        check(contains(d.plain_text(), "–") && contains(d.plain_text(), "…") &&
                  contains(d.plain_text(), "“q”"),
              "smart punctuation option transforms inline text");
        Options toc_opt;
        toc_opt.toc = true;
        Document toc = parse("[TOC]\n\n# A", toc_opt);
        check(!toc.blocks.empty() && toc.blocks[0].kind == BlockKind::Toc,
              "toc option recognizes [TOC]");
    }
    {
        std::string deep;
        for (int i = 0; i < 200; ++i) deep += "> ";
        deep += "text\n";
        Options opt;
        opt.max_depth = 8;
        Document d = parse(deep, opt);
        check(block_tree_depth(d.blocks) <= 10, "max_depth bounds container recursion");
        Options huge_opt;
        huge_opt.max_input_bytes = 32;
        Document truncated = parse(std::string(200, 'a'), huge_opt);
        check(truncated.plain_text().size() <= 32, "max_input_bytes truncates hostile input");
    }
    {
        const auto strong = txt::markdown::parse("Hola **Mundo**");
        check(strong.size() == 2 && strong[1].weight == FontWeight::Bold &&
                  strong[1].text == "Mundo",
              "text inline parser uses shared markdown parser");
        const auto ref = txt::markdown::parse("[x][r]\n\n[r]: https://r");
        check(!ref.empty() && ref[0].link && ref[0].href == "https://r",
              "text reference links resolve through shared parser");
        const auto entity = txt::markdown::parse("A &Aacute; B");
        check(entity.size() == 1 && entity[0].text == "A Á B",
              "text parser shares broad HTML5 entity table");
    }

    if (mdtest::g_failures == 0) std::printf("all markdown conformance tests passed\n");
    return mdtest::g_failures == 0 ? 0 : 1;
}
