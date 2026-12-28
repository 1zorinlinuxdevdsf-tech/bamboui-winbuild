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

// Deterministic stress/fuzz harness for parse, parse_inline, repair_stream,
// tex_to_unicode, serializers, search, limits/depth/length and Stream.
// AddressSanitizer-friendly: run this target under ASAN in CI if desired.

#include "markdown_test_util.hpp"

#include <bamboo/components/markdown/MarkdownApi.hpp>
#include <bamboo/components/text/TextMarkdown.hpp>

#include <chrono>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

namespace {

using namespace bamboo::markdown;
using mdtest::check;

struct Rng {
    uint64_t state = 0x9E3779B97F4A7C15ull;
    uint64_t next() {
        uint64_t x = state;
        x ^= x << 13;
        x ^= x >> 7;
        x ^= x << 17;
        state = x;
        return x;
    }
    size_t range(size_t n) { return n ? size_t(next() % n) : 0; }
    bool coin(int percent = 50) { return int(next() % 100) < percent; }
};

bool valid_inlines(const std::vector<Inline>& inlines, size_t source_size) {
    for (const Inline& n : inlines) {
        if (n.range.begin > n.range.end || n.range.end > source_size) return false;
        if (!valid_inlines(n.children, source_size)) return false;
    }
    return true;
}

bool valid_blocks(const std::vector<Block>& blocks, size_t source_size) {
    for (const Block& b : blocks) {
        if (b.range.begin > b.range.end || b.range.end > source_size) return false;
        if (b.task_offset > source_size) return false;
        if (!valid_inlines(b.inlines, source_size)) return false;
        for (const auto& row : b.rows) {
            for (const TableCell& cell : row) {
                if (cell.range.begin > cell.range.end || cell.range.end > source_size) return false;
                if (!valid_inlines(cell.content, source_size)) return false;
            }
        }
        if (!valid_blocks(b.children, source_size)) return false;
    }
    return true;
}

const std::vector<std::string> kSeeds = {
    "# Heading\n\nParagraph **bold** *em* ==mark== ~~del~~ `code` [l](https://x \"t\").\n",
    "---\ntitle: T\ntags: [a, b]\nmeta: {x: 1}\n---\n\nBody [^n]\n\n[^n]: note\n",
    "- [ ] task\n- [x] done\n  - nested\n\n3. ordered\n4. next\n",
    "> [!tip]+ title\n> quoted **body**\n>\n> > [!warning]-\n> > nested\n",
    "```cpp\nint main() { return 0; } // comment\n\t tabbed\n```\n\n~~~\ntilde\n~~~\n",
    "| a | b |\n| :-- | --: |\n| ``x|y`` | a \\| b |\n| only |\nTable: Cap\n",
    "<details open><summary>S</summary>\nBody\n<details><summary>I</summary>In</details>\n</details>\n",
    "::: warning Title\ncontent\n:::\n\nTerm\n: Def\n",
    "\\(x^2\\) \\(y\\) $z$\n\n$$\n\\frac{a}{b} + \\sqrt{x}\n$$\n",
    "<DETAILS OPEN><SUMMARY>X</SUMMARY>same</DETAILS>\n<div class=\"x\">raw</div>\n",
    "Text ^[inline note] [[Note#H|Alias]] ![[img.png]] #tag %%hidden%% :rocket:\n",
    "<!-- comment\nspanning -->\n\n    indented code\n\n---\n___\n",
    "\xEF\xBB\xBF---\ntitle: BOM\n---\n\nbody\n",
    "line one  \nline two\\\nline three\nsoft\nbreak\n",
};

std::string mutate(Rng& rng, const std::string& base) {
    std::string s = base;
    static const char* kTokens[] = {
        "**", "__", "~~", "==", "`", "``", "```", "~~~", "$", "$$", "\\(", "\\)",
        "\\[", "\\]", "[[", "]]", "![[", "[^", "]", "[", "(", ")", "|", ":---", "<details>",
        "</details>", "<summary>", "</summary>", "> ", "- ", "1. ", "0. ", "---", "+++", ":::",
        "\n", "\n\n", "\t", "  ", "&amp;", "&#xD800;", "&NotEqualTilde;", "\xFF", "\0",
        "x", "word", "#", "!", "\\", "%", "=", "$"
    };
    const int ops = 1 + int(rng.range(40));
    for (int i = 0; i < ops && s.size() < 4096; ++i) {
        const int op = int(rng.range(5));
        if (op == 0 || s.empty()) {
            const std::string tok = rng.coin(10) ? kSeeds[rng.range(kSeeds.size())]
                                                 : std::string(kTokens[rng.range(sizeof(kTokens) /
                                                                                 sizeof(kTokens[0]))]);
            const size_t pos = rng.range(s.size() + 1);
            s.insert(pos, tok.substr(0, std::min<size_t>(tok.size(), 64)));
        } else if (op == 1) {
            const size_t pos = rng.range(s.size());
            const size_t len = 1 + rng.range(std::min<size_t>(32, s.size() - pos));
            s.erase(pos, len);
        } else if (op == 2) {
            const size_t pos = rng.range(s.size() + 1);
            s.insert(pos, 1, char(' ' + rng.range(95)));
        } else if (op == 3) {
            const size_t a = rng.range(s.size());
            const size_t b = rng.range(s.size());
            const size_t lo = std::min(a, b), hi = std::max(a, b);
            if (hi > lo) s.insert(rng.range(s.size() + 1), s.substr(lo, std::min<size_t>(64, hi - lo)));
        } else {
            s.resize(rng.range(s.size() + 1));
        }
    }
    if (s.size() > 4096) s.resize(4096);
    return s;
}

} // namespace

int main() {
    using namespace bamboo::markdown;
    Rng rng;
    const auto start = std::chrono::steady_clock::now();
    int iterations = 1000;
    for (int iter = 0; iter < iterations; ++iter) {
        const std::string& seed = kSeeds[rng.range(kSeeds.size())];
        const std::string source = mutate(rng, seed);
        Options opt;
        opt.gfm = rng.coin(85);
        opt.obsidian = rng.coin(80);
        opt.math = rng.coin(80);
        opt.frontmatter = rng.coin(80);
        opt.emoji = rng.coin(70);
        opt.html = rng.coin(80);
        opt.containers = rng.coin(50);
        opt.definitions = rng.coin(50);
        opt.block_ids = rng.coin(50);
        opt.heading_attributes = rng.coin(50);
        opt.inline_footnotes = rng.coin(50);
        opt.super_script = rng.coin(50);
        opt.smart_punctuation = rng.coin(40);
        opt.email_autolinks = rng.coin(50);
        opt.toc = rng.coin(30);
        opt.max_depth = 1 + int(rng.range(32));
        opt.max_blocks = 20 + size_t(rng.range(500));
        opt.max_inlines = 50 + size_t(rng.range(2000));
        opt.max_columns = 1 + int(rng.range(16));
        opt.max_table_rows = 1 + size_t(rng.range(64));
        opt.max_input_bytes = 128 + size_t(rng.range(4096));
        opt.max_footnotes = 16;
        opt.max_references = 64;

        Document doc = parse(source, opt);
        if (!valid_blocks(doc.blocks, source.size())) {
            check(false, "fuzz parse produced out-of-range block/inline offsets");
            std::printf("  iteration %d source=[%s]\n", iter, source.c_str());
            break;
        }
        for (const Footnote& fn : doc.footnotes) {
            if (!valid_blocks(fn.blocks, source.size())) {
                check(false, "fuzz parse produced out-of-range footnote offsets");
                break;
            }
        }
        const std::string plain = doc.plain_text();
        const std::string html = to_html(doc);
        const std::string md = to_markdown(doc);
        if (html.size() > source.size() * 32 + 4096 || md.size() > source.size() * 32 + 4096) {
            check(false, "fuzz serializer output explosion");
            break;
        }
        if (doc.footnotes.size() > opt.max_footnotes) {
            check(false, "fuzz footnote limit respected");
            break;
        }
        const std::string repaired = repair_stream(source);
        if (repaired.size() > source.size() + 4096) {
            check(false, "fuzz repair_stream output bounded");
            break;
        }
        parse(repaired, opt);
        parse_inline(source.substr(0, std::min<size_t>(source.size(), 512)), opt);
        bamboo::txt::markdown::parse(source.substr(0, std::min<size_t>(source.size(), 512)));
        (void)search(doc, source.substr(rng.range(source.size() + 1), rng.range(10)));

        Stream stream(opt);
        size_t pos = 0;
        while (pos < source.size()) {
            const size_t chunk = 1 + rng.range(64);
            stream.append(std::string_view(source).substr(pos, chunk));
            pos += chunk;
            auto snapshot = stream.document();
            if (!snapshot) {
                check(false, "fuzz stream document is never null");
                break;
            }
            if (!valid_blocks(snapshot->blocks, source.size() + 64)) {
                check(false, "fuzz stream document ranges valid");
                break;
            }
        }
        if (mdtest::g_failures) break;
        std::string copy = source;
        if (!copy.empty()) {
            const uint32_t at = uint32_t(rng.range(copy.size()));
            toggle_task(copy, at, rng.coin());
        }
    }

    // Pathological inputs / limits / TeX nesting / entities.
    {
        std::string deep(2000, '>');
        deep += " text";
        Options opt;
        opt.max_depth = 6;
        Document d = parse(deep, opt);
        check(!d.empty(), "deep blockquote prefix parses within depth limit");

        std::string nested_details;
        for (int i = 0; i < 300; ++i) nested_details += "<details><summary>s</summary>";
        nested_details += "x";
        for (int i = 0; i < 300; ++i) nested_details += "</details>";
        Document dd = parse(nested_details, opt);
        check(!dd.empty(), "deep nested details safe at max_depth");

        std::string brackets(5000, '[');
        auto inl = parse_inline(brackets);
        check(!inl.empty(), "5000 brackets parse without hang");
        std::string dollars(100, '$');
        parse_inline(dollars);
        std::string stars(2000, '*');
        parse_inline(stars);
        std::string backticks(2000, '`');
        parse_inline(backticks);
        std::string backslashes(2000, '\\');
        parse_inline(backslashes);

        std::string braces;
        for (int i = 0; i < 300; ++i) braces += "\\frac{";
        braces += "x";
        for (int i = 0; i < 300; ++i) braces += "}{y}";
        const std::string tex = tex_to_unicode(braces);
        check(tex.size() < 100000, "deep TeX fraction nesting bounded");
        std::string long_tex(200000, 'a');
        check(tex_to_unicode(long_tex).size() <= 65536, "tex_to_unicode input capped");

        Options cap;
        cap.max_input_bytes = 100;
        cap.max_blocks = 3;
        Document huge = parse(std::string(10000, 'a'), cap);
        check(huge.blocks.size() <= 3, "max_blocks cap enforced");
        check(huge.plain_text().size() <= 100, "max_input_bytes cap enforced");
        Options inline_cap;
        inline_cap.max_inlines = 1;
        auto capped = parse_inline(std::string(5000, 'x'), inline_cap);
        check(!capped.empty(), "inline budget caps huge inline input");
        Document invalid = parse(std::string("a\x00b\xFF\xFE &NotEqualTilde; &#xDFFF;"));
        check(!invalid.empty(), "NUL/invalid UTF-8/surrogates parse safely");

        std::string details_tail = std::string("<details><summary>S</summary>Bo") +
                                   std::string("dy");
        Document partial = parse(details_tail);
        check(!partial.empty(), "unterminated details falls back safely");
    }

    const auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(
                             std::chrono::steady_clock::now() - start)
                             .count();
    if (mdtest::g_failures == 0) {
        std::printf("all markdown fuzz/stress tests passed (%d iterations, %lld ms)\n",
                    iterations, (long long)elapsed);
    }
    return mdtest::g_failures == 0 ? 0 : 1;
}
