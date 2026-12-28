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

// Markdown without a window: the parser (blocks, inlines, extensions), the
// utility surface (slugs, plain text, tasks, stream repair) and the renderer
// built into a frame (structure, text content, link regions).

#include <bamboo/bamboo.hpp>
#include <bamboo/components/markdown/MarkdownApi.hpp>

#include "input/input.hpp"
#include "layout/layout.hpp"

#include <cstdio>
#include <cstdlib>
#include <functional>
#include <map>
#include <set>
#include <string>
#include <vector>

namespace {

int g_failures = 0;

void check(bool ok, const char* what) {
    if (!ok) {
        ++g_failures;
        std::printf("FAIL: %s\n", what);
    }
}

struct TestUi final : bamboo::Ui {
    bamboo::Theme theme_value = bamboo::Theme::dark();
    bamboo::ComponentRegistry registry;
    int repaints = 0;
    float scroll_y = 0.0f;
    std::string clipboard;
    uint64_t next_timer = 1;
    std::map<uint64_t, std::function<void()>> timers;

    bamboo::Theme& theme() override { return theme_value; }
    bamboo::ComponentRegistry& components() override { return registry; }
    float scale() const override { return 1.0f; }
    float width() const override { return 760.0f; }
    float height() const override { return 2400.0f; }
    void request_repaint() override { ++repaints; }
    float scroll_offset(std::string_view) override { return scroll_y; }
    uint64_t schedule_after(float, std::function<void()> callback) override {
        const uint64_t id = next_timer++;
        timers[id] = std::move(callback);
        return id;
    }
    void cancel_scheduled(uint64_t id) override { timers.erase(id); }
    void run_scheduled() {
        auto pending = std::move(timers);
        timers.clear();
        for (auto& entry : pending) {
            if (entry.second) entry.second();
        }
    }
    void set_clipboard_text(const std::string& text) override { clipboard = text; }
    void show_overlay(std::string, const bamboo::Props&, float, float) override {}
    void hide_overlay() override {}
};

bamboo::NodeId first_text(const bamboo::Frame& frame, bamboo::NodeId id) {
    if (frame.node(id).kind == bamboo::NodeKind::Text) return id;
    for (const bamboo::NodeId child : frame.node(id).children) {
        if (const bamboo::NodeId found = first_text(frame, child);
            found != bamboo::kInvalidNode) {
            return found;
        }
    }
    return bamboo::kInvalidNode;
}

// All text a subtree renders, for structural assertions.
void gather_text(const bamboo::Frame& frame, bamboo::NodeId id, std::string& out) {
    const bamboo::Node& node = frame.node(id);
    if (node.kind == bamboo::NodeKind::Text) {
        out += node.text;
        out += '\n';
    }
    for (const bamboo::NodeId child : node.children) gather_text(frame, child, out);
}

int count_kind(const bamboo::Frame& frame, bamboo::NodeId id, bamboo::NodeKind kind) {
    int n = frame.node(id).kind == kind ? 1 : 0;
    for (const bamboo::NodeId child : frame.node(id).children) n += count_kind(frame, child, kind);
    return n;
}

int count_svg_icons(const bamboo::Frame& frame, bamboo::NodeId id) {
    int n = frame.node(id).icon_svg.empty() ? 0 : 1;
    for (const bamboo::NodeId child : frame.node(id).children) {
        n += count_svg_icons(frame, child);
    }
    return n;
}

bool contains(const std::string& haystack, std::string_view needle) {
    return haystack.find(needle) != std::string::npos;
}

const char* kDoc = R"md(---
title: Release notes
tags: [ui, engine]
---

# BamboUI 2.0

A **fast** engine with *beautiful* text, `inline code`, ==highlights==, ~~old~~ and
a [link](https://example.com). Keyboard: <kbd>Ctrl</kbd>+<kbd>K</kbd>. :rocket:

## Lists

- [x] Ship the parser
- [ ] Write the docs
  - nested item with a [[Wiki Note|wiki link]]
- plain bullet #engine

1. first
2. second

> A plain quote with **strong** text.

> [!tip] Pro tip
> Callouts fold with the **+** marker.
>
> > [!warning]-
> > And nest.

## Code

```cpp
int main() {
    return 0; // hi
}
```

```json
{"a": 1, "b": [true, null]}
```

## Table

| Name | Kind | Size |
| :--- | :--: | ---: |
| alpha | lens | 12 |
| beta | panel | 4 |

---

## Math

Inline $E = mc^2$ and a block:

$$
\frac{a+b}{2} = \sqrt{x}
$$

## More

![diagram](missing.png)

<details open>
<summary>Details</summary>

Hidden body with a footnote[^one].

</details>

[^one]: The footnote body.

[ref]: https://ref.example "Ref title"

A [reference link][ref] and a bare https://bare.example/path. 
)md";

} // namespace

int main() {
    using namespace bamboo;
    using namespace bamboo::markdown;

    // ── Blocks ──────────────────────────────────────────────────────────────
    const Document doc = parse(kDoc);
    check(!doc.blocks.empty(), "parses blocks");
    check(doc.properties.size() == 2, "frontmatter properties");
    check(doc.properties[0].first == "title" && doc.properties[0].second == "Release notes",
          "frontmatter value");
    check(doc.properties[1].second == "ui, engine", "frontmatter list");

    const auto headings = doc.headings();
    check(headings.size() >= 5, "collects headings");
    check(headings[0].level == 1 && headings[0].text == "BamboUI 2.0", "h1 text");
    check(headings[0].id == "bamboui-20", "slug for the anchor");
    bool lists = false, tasks = false, tables = false, code = false, quotes = false,
         callouts = false, math = false, details = false, rules = false, images = false;
    int task_done = -1, task_open = -1;
    walk(doc, [&](const Block& b, int) {
        if (b.kind == BlockKind::List) lists = true;
        if (b.kind == BlockKind::Table) tables = true;
        if (b.kind == BlockKind::CodeBlock) code = true;
        if (b.kind == BlockKind::Quote) quotes = true;
        if (b.kind == BlockKind::Callout) callouts = true;
        if (b.kind == BlockKind::MathBlock) math = true;
        if (b.kind == BlockKind::Details) details = true;
        if (b.kind == BlockKind::ThematicBreak) rules = true;
        if (b.kind == BlockKind::ListItem && b.task >= 0) {
            tasks = true;
            if (task_done < 0 && b.task == 1) task_done = 1;
            if (task_open < 0 && b.task == 0) task_open = 0;
        }
        for (const Inline& in : b.inlines) {
            if (in.kind == InlineKind::Image) images = true;
        }
    });
    if (!(lists && tasks && tables && code && quotes && callouts && math && details && rules &&
          images)) {
        std::printf("kinds: lists=%d tasks=%d tables=%d code=%d quotes=%d callouts=%d math=%d "
                    "details=%d rules=%d images=%d\n",
                    lists, tasks, tables, code, quotes, callouts, math, details, rules, images);
    }
    check(lists && tasks && tables && code && quotes && callouts && math && details && rules &&
              images,
          "every block kind is represented");
    check(task_done == 1 && task_open == 0, "task list states");
    check(doc.footnotes.size() == 1, "footnotes collected");
    check(doc.footnotes[0].number == 1, "footnote numbered by reference");
    check(doc.references.count("ref") == 1, "reference definition");
    check(doc.references.at("ref").first == "https://ref.example", "reference href");

    // ── Inlines ─────────────────────────────────────────────────────────────
    const std::vector<Inline> inl = parse_inline(
        "**bold** *it* ~~del~~ ==mark== `code` [a](https://a) ![alt](i.png) [[N]] #tag $x^2$ :fire: &amp; <kbd>K</kbd>");
    std::set<InlineKind> kinds;
    for (const Inline& n : inl) kinds.insert(n.kind);
    check(kinds.count(InlineKind::Strong) && kinds.count(InlineKind::Emphasis) &&
              kinds.count(InlineKind::Strikethrough) && kinds.count(InlineKind::Highlight) &&
              kinds.count(InlineKind::Code) && kinds.count(InlineKind::Link) &&
              kinds.count(InlineKind::Image) && kinds.count(InlineKind::WikiLink) &&
              kinds.count(InlineKind::Tag) && kinds.count(InlineKind::Math) &&
              kinds.count(InlineKind::Kbd),
          "every inline kind parses");

    // CommonMark emphasis rules that break naive parsers.
    const auto snake = parse_inline("foo_bar_baz");
    check(snake.size() == 1 && snake[0].kind == InlineKind::Text, "intraword underscore stays literal");
    const auto em = parse_inline("***both***");
    std::set<InlineKind> em_kinds;
    for (const Inline& n : em) {
        em_kinds.insert(n.kind);
        for (const Inline& c : n.children) em_kinds.insert(c.kind);
    }
    check(em_kinds.count(InlineKind::Strong) && em_kinds.count(InlineKind::Emphasis),
          "triple emphasis nests strong and emphasis");
    const auto esc = parse_inline("\\*not emphasis\\*");
    check(plain_text(esc) == "*not emphasis*", "backslash escapes");

    // Autolinks, entities, emoji.
    const auto auto_link = parse_inline("<https://auto.example>");
    check(auto_link.size() == 1 && auto_link[0].href == "https://auto.example", "angle autolink");
    check(plain_text(parse_inline("&copy; &amp; &#65;")) == "© & A", "entities decode");
    check(plain_text(parse_inline("&Aacute; &NotEqualTilde;")) == "Á ≂̸",
          "broad HTML5 named entities decode");
    check(plain_text(parse_inline("&#xD800;")) == "\xEF\xBF\xBD",
          "surrogate numeric entity becomes U+FFFD");
    check(slug("Café, World!") == "café-world", "Unicode slug");
    check(plain_text(parse_inline("==x **bold** [l](https://x)==")) == "x bold l",
          "highlight preserves nested plain text");
    check(parse_inline("\\(x^2\\)").size() == 1 &&
              parse_inline("\\(x^2\\)")[0].kind == InlineKind::Math,
          "\\(...\\) inline math parses");
    check(contains(Document{}.tags().empty() ? std::string("empty") : std::string(), "empty"),
          "empty document has no tags");
    check(contains(parse("a #tag").tags().at(0), "tag"), "Document::tags collects tags");
    check(contains(to_html(parse("# T\n\n<script>x</script>")), "&lt;script&gt;"),
          "to_html escapes raw HTML");
    check(!search(parse("hello world"), "world").empty(), "search finds matches");
    check(plain_text(parse_inline(":rocket:")) == "🚀", "emoji shortcode");
    check(plain_text(parse_inline(":nope:")) == ":nope:", "unknown shortcode stays literal");

    // Math is converted, not left as TeX.
    check(tex_to_unicode("\\alpha^2 + \\beta") == "α² + β", "tex greek and superscript");
    check(tex_to_unicode("\\frac{a}{b}") == "a⁄b", "tex fraction");
    check(tex_to_unicode("\\sqrt{x}") == "√x", "tex square root");
    check(tex_to_unicode("\\mathbb{R}") == "ℝ", "tex blackboard");

    // Slugs, plain text, task toggling.
    check(slug("Hello, World!") == "hello-world", "slug punctuation");
    check(slug("  Spaces  ") == "spaces", "slug trims");
    check(plain_text(parse_inline("a **b** `c`")) == "a b c", "plain text of runs");
    check(plain_text(parse_inline("a\nb")) == "a b", "soft break becomes a space");
    check(plain_text(parse_inline("a  \nb")) == "a\nb", "hard break becomes a newline");
    std::string source = "- [ ] item\n";
    const size_t at = source.find("[ ") + 1;
    check(toggle_task(source, uint32_t(at), true) && source == "- [x] item\n", "toggle task on");
    check(toggle_task(source, uint32_t(at), false) && source == "- [ ] item\n", "toggle task off");
    check(!toggle_task(source, 0, true), "toggle rejects a non-marker offset");

    // ── Streaming ───────────────────────────────────────────────────────────
    check(repair_stream("plain **bold") == "plain **bold**", "repair closes bold");
    check(repair_stream("`code") == "`code`", "repair closes code");
    check(repair_stream("just **") == "just ", "repair drops a dangling opener");
    check(repair_stream("```cpp\nint x;") == "```cpp\nint x;", "fences need no repair");

    Stream stream;
    stream.append("Hello **wor");
    auto partial = stream.document();
    check(partial && !partial->blocks.empty(), "stream parses a partial document");
    stream.append("ld**!\n\nSecond paragraph");
    auto grown = stream.document();
    check(grown && grown->blocks.size() == 2, "stream grows a block");
    check(plain_text(parse_inline("x")) == "x", "sanity");
    check(grown->plain_text().find("Hello world!") != std::string::npos, "stream repaired text");

    // ── Highlighting ────────────────────────────────────────────────────────
    const std::string code_text = "int main() { return 0; } // done";
    const auto tokens = highlight("cpp", code_text);
    bool keyword = false, number = false, comment = false;
    for (const Token& t : tokens) {
        if (t.kind == TokenKind::Keyword) keyword = true;
        if (t.kind == TokenKind::Number) number = true;
        if (t.kind == TokenKind::Comment) comment = true;
    }
    check(keyword && number && comment, "cpp highlighting covers keyword/number/comment");
    check(!highlight("json", "{\"a\": 1}").empty(), "json highlighting");
    check(!highlight("html", "<a href=\"x\">t</a>").empty(), "html highlighting");
    check(highlight("nolang", "plain").empty(), "unknown language stays plain");

    // ── Renderer ────────────────────────────────────────────────────────────
    TestUi ui;
    Frame frame;
    frame.begin(760.0f, 2400.0f, 1);
    detail::set_frame(&frame);
    ViewProps props;
    props.source = kDoc;
    props.key = "test";
    props.typography.max_width = 720.0f;
    Element root = view(ui, props);
    check(root.valid(), "view builds an element tree");
    check(count_kind(frame, root.id(), NodeKind::Text) > 40, "document renders many text nodes");
    std::string all;
    gather_text(frame, root.id(), all);
    check(contains(all, "BamboUI 2.0"), "heading text rendered");
    check(contains(all, "Ship the parser"), "list item rendered");
    check(contains(all, "Pro tip"), "callout title rendered");
    check(contains(all, "Footnote"), "footnote section rendered");
    check(contains(all, "mc²"), "inline math rendered as unicode");

    layout::compute(frame, root.id(), 760.0f, 2400.0f, 1.0f);
    // Link regions come from layout: the document must expose the links it
    // drew so input can resolve them.
    int links = 0;
    for (NodeId i = 0; i < NodeId(frame.node_count()); ++i) {
        links += int(frame.node(i).links.size());
    }
    check(links >= 3, "inline links produce hit regions");
    // on_link interception + anchors: a handler receives the event.
    LinkEvent seen;
    bool handled = false;
    props.on_link = [&](const LinkEvent& e) {
        seen = e;
        handled = true;
        return true;
    };
    Element root2 = view(ui, props);
    (void)root2;

    // Callout icons are vector marks in a centered square box and can be
    // disabled or overridden per type without rewriting the document.
    {
        bamboo::Frame note_frame;
        note_frame.begin(600.0f, 400.0f, 1);
        detail::set_frame(&note_frame);
        const char* note_src = "> [!note] Desk note\n> Body line.";

        ViewProps np;
        np.source = note_src;
        np.key = "note_default";
        Element default_note = view(ui, np);
        check(count_svg_icons(note_frame, default_note.id()) == 1,
              "default note callout draws the centered vector icon");

        ViewProps hidden = np;
        hidden.key = "note_hidden";
        hidden.callout_icons = false;
        Element hidden_note = view(ui, hidden);
        check(count_svg_icons(note_frame, hidden_note.id()) == 0,
              "callout_icons=false removes the leading icon");

        ViewProps resolved = np;
        resolved.key = "note_resolved";
        std::string asked_type;
        resolved.resolve_callout_icon = [&](std::string_view type) {
            asked_type = std::string(type);
            return std::string();
        };
        Element resolved_note = view(ui, resolved);
        check(asked_type == "note" && count_svg_icons(note_frame, resolved_note.id()) == 0,
              "resolve_callout_icon receives the type and an empty result hides the icon");

        resolved.key = "note_resolved_glyph";
        resolved.resolve_callout_icon = [](std::string_view) { return std::string("N"); };
        Element glyph_note = view(ui, resolved);
        std::string glyph_text;
        gather_text(note_frame, glyph_note.id(), glyph_text);
        check(contains(glyph_text, "N") &&
                  count_svg_icons(note_frame, glyph_note.id()) == 0,
              "resolve_callout_icon can return a text glyph");

        resolved.key = "note_resolved_svg";
        resolved.resolve_callout_icon = [](std::string_view) {
            return std::string("<svg viewBox=\"0 0 24 24\"><circle cx=\"12\" cy=\"12\" r=\"8\"/></svg>");
        };
        Element svg_note = view(ui, resolved);
        check(count_svg_icons(note_frame, svg_note.id()) == 1,
              "resolve_callout_icon can return a custom SVG");

        ViewProps hooked = np;
        hooked.key = "note_hooked";
        int head_hooks = 0, icon_hooks = 0, title_hooks = 0;
        hooked.parts.callout_head = [&](Element&) { ++head_hooks; };
        hooked.parts.callout_icon = [&](Element&) { ++icon_hooks; };
        hooked.parts.callout_title = [&](Element&) { ++title_hooks; };
        Element hooked_note = view(ui, hooked);
        (void)hooked_note;
        check(head_hooks == 1 && icon_hooks == 1 && title_hooks == 1,
              "callout head/icon/title parts hooks are applied");
    }
    detail::set_frame(nullptr);
    check(!handled, "handler is not called during build");

    // Soft breaks must be in the runs, not only in the node text: the painted
    // glyphs and the selection offsets share one string.
    {
        TestUi soft_ui;
        Frame sf;
        sf.begin(400.0f, 200.0f, 6);
        detail::set_frame(&sf);
        ViewProps sp;
        sp.source = "one\ntwo";
        sp.key = "soft";
        Element r = view(soft_ui, sp);
        const NodeId tn = first_text(sf, r.id());
        check(tn != kInvalidNode && sf.node(tn).text == "one two",
              "soft break is painted as a space");
        if (tn != kInvalidNode) {
            std::string joined;
            for (const TextRun& run : sf.node(tn).runs) joined += run.text;
            check(joined == sf.node(tn).text, "runs cover the node text exactly");
        }
        detail::set_frame(nullptr);
    }

    // Streaming caret API: overlay (no layout shift / copy leak), disable,
    // custom SVG, and open-mark repair for raw streamed sources.
    {
        struct StreamRender {
            float para_h = 0.0f;
            bool glyph = false;
            bool svg = false;
            bool clean_main = false;
            std::string text;
        };
        auto render_stream = [](uint32_t gen, bool streaming, StreamingCaretMode mode,
                                const std::string& svg, const std::string& source) {
            TestUi sui;
            Frame sframe;
            sframe.begin(400.0f, 300.0f, gen);
            detail::set_frame(&sframe);
            ViewProps sp;
            sp.source = source;
            sp.key = "stream_caret";
            sp.streaming = streaming;
            sp.streaming_caret = mode;
            sp.streaming_svg = svg;
            Element r = view(sui, sp);
            layout::compute(sframe, r.id(), 400.0f, 300.0f, 1.0f);
            StreamRender out;
            if (!sframe.node(r.id()).children.empty()) {
                out.para_h = sframe.node(sframe.node(r.id()).children.front()).rect.h;
            }
            for (NodeId i = 0; i < NodeId(sframe.node_count()); ++i) {
                const Node& n = sframe.node(i);
                if (n.kind == NodeKind::Text && n.text == "\u258D") out.glyph = true;
                if (n.kind == NodeKind::Text && n.text == "Hello streaming") out.clean_main = true;
                if (!n.icon_svg.empty() && n.icon_svg == svg) out.svg = true;
                if (n.kind == NodeKind::Text && !n.text_placeholder) {
                    out.text += n.text;
                    out.text += '\n';
                }
            }
            detail::set_frame(nullptr);
            return out;
        };
        const std::string custom_svg =
            "<svg xmlns=\"http://www.w3.org/2000/svg\" viewBox=\"0 0 8 8\">"
            "<rect width=\"8\" height=\"8\"/></svg>";
        const auto base = render_stream(61, false, StreamingCaretMode::Block, "", "Hello **streaming**");
        const auto block = render_stream(62, true, StreamingCaretMode::Block, "", "Hello **streaming**");
        const auto none = render_stream(63, true, StreamingCaretMode::None, "", "Hello **streaming**");
        const auto svg = render_stream(64, true, StreamingCaretMode::Svg, custom_svg,
                                       "Hello **streaming**");
        check(base.clean_main, "non-streaming paragraph keeps its plain text");
        check(block.clean_main && block.glyph, "block caret is a separate overlay node");
        check(none.clean_main && !none.glyph, "streaming caret can be disabled");
        check(svg.clean_main && svg.svg && !svg.glyph,
              "streaming caret can be replaced by a custom SVG");
        check(std::abs(block.para_h - base.para_h) < 0.01f &&
                  std::abs(none.para_h - base.para_h) < 0.01f &&
                  std::abs(svg.para_h - base.para_h) < 0.01f,
              "streaming indicators never change paragraph height");
        const auto repaired = render_stream(65, true, StreamingCaretMode::None, "",
                                            "hello **bold");
        check(contains(repaired.text, "hello bold") && !contains(repaired.text, "**"),
              "streaming view repairs open marks in raw sources");
    }

    // Embeds: a note rendered inside the document, and the recursion limit.
    {
        TestUi embed_ui;
        Frame ef;
        ef.begin(600.0f, 1200.0f, 4);
        detail::set_frame(&ef);
        ViewProps ep;
        ep.source = "Before\n\n![[Note]]\n\nAfter";
        ep.key = "embed";
        ep.resolve_embed = [](std::string_view target) -> std::optional<std::string> {
            if (target == "Note") return std::string("# Embedded\n\nBody text");
            return std::nullopt;
        };
        Element root_embed = view(embed_ui, ep);
        std::string text;
        gather_text(ef, root_embed.id(), text);
        check(contains(text, "Embedded") && contains(text, "Body text"), "embed renders the note");
        check(contains(text, "Before") && contains(text, "After"), "text around the embed stays");
        detail::set_frame(nullptr);
    }
    {
        // A note that embeds itself stops at embed_depth instead of recursing.
        TestUi loop_ui;
        Frame lf;
        lf.begin(600.0f, 600.0f, 5);
        detail::set_frame(&lf);
        ViewProps lp;
        lp.source = "![[Loop]]";
        lp.key = "loop";
        lp.embed_depth = 2;
        lp.resolve_embed = [](std::string_view) -> std::optional<std::string> {
            return std::string("![[Loop]]");
        };
        Element root_loop = view(loop_ui, lp);
        check(root_loop.valid(), "self-embedding stops at the depth limit");
        detail::set_frame(nullptr);
    }

    // Editing: click a block, splice its raw source, Esc back to rich.
    {
        TestUi edit_ui;
        Frame ef;
        ef.begin(600.0f, 1200.0f, 7);
        detail::set_frame(&ef);
        std::string src = "# Title\n\nHello world\n\nTail paragraph";
        std::string changed;
        ViewProps ep;
        ep.source = src;
        ep.editing = true;
        ep.key = "edit";
        ep.on_edit = [&src, &changed](uint32_t begin, uint32_t end, std::string_view text) {
            if (begin <= end && end <= src.size()) src.replace(begin, end - begin, text);
            changed = src;
        };
        Element r = view(edit_ui, ep);
        NodeId hello = kInvalidNode;
        for (NodeId i = 0; i < NodeId(ef.node_count()); ++i) {
            if (ef.node(i).kind == NodeKind::Text && ef.node(i).text == "Hello world") hello = i;
        }
        check(hello != kInvalidNode, "the paragraph renders in preview");
        if (hello != kInvalidNode && ef.node(hello).on_click) {
            auto click = ef.node(hello).on_click;
            click();
        }
        check(edit_ui.state().get_int("edit#editing", -1) == int(src.find("Hello world")),
              "clicking a block opens it for editing");
        Element r2 = view(edit_ui, ep);
        (void)r2;
        NodeId ed = kInvalidNode;
        for (NodeId i = 0; i < NodeId(ef.node_count()); ++i) {
            if (ef.node(i).editable) ed = i;
        }
        check(ed != kInvalidNode && ef.node(ed).text == "Hello world",
              "the editor shows the block's raw source");
        if (ed != kInvalidNode) {
            auto change = ef.node(ed).on_text_change;
            if (change) change("Hello **there**");
            check(src == "# Title\n\nHello **there**\n\nTail paragraph",
                  "the edit is spliced into the host source");
            check(changed == src, "on_edit reports the spliced source");
            auto escape = ef.node(ed).on_escape;
            if (escape) escape();
            check(edit_ui.state().get_int("edit#editing", -1) == -1,
                  "Esc returns to the rendered view");
        }
        ep.source = src; // the host publishes the new source next frame
        Element r4 = view(edit_ui, ep);
        std::string text;
        gather_text(ef, r4.id(), text);
        check(contains(text, "there"), "the edited text renders again");
        bool saw_text = false, saw_bold = false;
        for (NodeId i = 0; i < NodeId(ef.node_count()); ++i) {
            if (ef.node(i).kind != NodeKind::Text) continue;
            if (!contains(ef.node(i).text, "there")) continue;
            saw_text = true;
            for (const TextRun& run : ef.node(i).runs) {
                if (run.text == "there" &&
                    (run.weight >= FontWeight::SemiBold || run.weight_num >= 600.0f)) {
                    saw_bold = true;
                }
            }
        }
        check(saw_text && saw_bold, "the new emphasis is parsed and painted bold");
        detail::set_frame(nullptr);
    }

    // Virtualization: measure once, then mount only the window.
    {
        TestUi vui;
        Frame vf;
        vf.begin(600.0f, 400.0f, 9);
        detail::set_frame(&vf);
        std::string big;
        for (int i = 0; i < 40; ++i) {
            big += "Paragraph " + std::to_string(i) +
                   " with enough words to wrap onto two lines in a narrow viewport.\n\n";
        }
        ViewProps vp;
        vp.source = big;
        vp.key = "vtest";
        vp.scroll = true;
        vp.virtualize = true;
        vp.virtual_width = 520.0f;
        vp.virtual_height = 200.0f;
        Element vr = view(vui, vp);
        const std::string prefix = "vtest#block:";
        auto count_blocks = [&](const Frame& f) {
            int count = 0;
            for (NodeId i = 0; i < NodeId(f.node_count()); ++i) {
                if (f.node(i).key.rfind(prefix, 0) == 0) ++count;
            }
            return count;
        };
        check(count_blocks(vf) == 40, "the first virtual frame measures every block");
        layout::compute(vf, vr.id(), 600.0f, 400.0f, 1.0f);
        vui.run_scheduled();
        vui.scroll_y = 1200.0f;
        vf.begin(600.0f, 400.0f, 10);
        vp.source = big;
        Element vr2 = view(vui, vp);
        (void)vr2;
        const int mounted = count_blocks(vf);
        check(mounted > 0 && mounted < 40, "after measuring, only the window is mounted");
        int first = 40;
        for (NodeId i = 0; i < NodeId(vf.node_count()); ++i) {
            const std::string& k = vf.node(i).key;
            if (k.rfind(prefix, 0) == 0) {
                first = std::min(first, std::atoi(k.c_str() + prefix.size()));
            }
        }
        check(first > 0, "the window starts after the blocks above the viewport");
        detail::set_frame(nullptr);
    }

    // Outline and registry.
    {
        Frame f2;
        f2.begin(300.0f, 800.0f, 2);
        detail::set_frame(&f2);
        Element ol = outline(ui, doc, "test");
        check(ol.valid(), "outline builds");
        check(count_kind(f2, ol.id(), NodeKind::Text) >= 5, "outline lists headings");
        detail::set_frame(nullptr);
    }
    {
        ComponentRegistry registry;
        load_components(registry);
        check(registry.has("markdown"), "markdown component is registered");
        Props p;
        p.set("source", "# Hi");
        Frame f3;
        f3.begin(400.0f, 300.0f, 3);
        detail::set_frame(&f3);
        Element built = registry.create("markdown", ui, p);
        check(built.valid(), "registry builds a markdown view");
        std::string text;
        gather_text(f3, built.id(), text);
        check(contains(text, "Hi"), "registry view renders the source");
        const std::string svg =
            "<svg xmlns=\"http://www.w3.org/2000/svg\" viewBox=\"0 0 8 8\">"
            "<circle cx=\"4\" cy=\"4\" r=\"3\"/></svg>";
        Props ps;
        ps.set("source", "Hi **there");
        ps.set("streaming", true);
        ps.set("streaming_caret", "svg");
        ps.set("streaming_svg", svg);
        ps.set("streaming_color", "#ff8800");
        Frame f4;
        f4.begin(400.0f, 300.0f, 66);
        detail::set_frame(&f4);
        Element built_svg = registry.create("markdown", ui, ps);
        bool found_svg = false;
        bool found_tint = false;
        for (NodeId i = 0; i < NodeId(f4.node_count()); ++i) {
            const Node& n = f4.node(i);
            if (n.icon_svg == svg) {
                found_svg = true;
                if (n.icon_tinted && n.icon_tint.r == 0xff && n.icon_tint.g == 0x88 &&
                    n.icon_tint.b == 0x00) found_tint = true;
            }
        }
        check(built_svg.valid() && found_svg && found_tint,
              "registry props configure a custom streaming SVG with tint");
        detail::set_frame(nullptr);
    }

    if (g_failures == 0) std::printf("all markdown tests passed\n");
    return g_failures == 0 ? 0 : 1;
}