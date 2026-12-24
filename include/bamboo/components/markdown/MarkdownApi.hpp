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
#include <bamboo/component/props.hpp>
#include <bamboo/components/markdown/MarkdownDocument.hpp>
#include <bamboo/components/markdown/MarkdownTypes.hpp>
#include <bamboo/ui/element.hpp>

#include <functional>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace bamboo {
class Ui;
} // namespace bamboo

namespace bamboo::markdown {

// ── Rendering ───────────────────────────────────────────────────────────────

// Markdown source -> UI, with every default. The parse is cached by source,
// so calling this on every build costs one hash when nothing changed.
Element view(Ui& ui, std::string_view source);
// Full control: typography, parts, events, render hooks (MarkdownTypes.hpp).
Element view(Ui& ui, const ViewProps& props);
// A clickable table of contents for a document (scrolls to each heading in
// the view that uses the same `key`).
Element outline(Ui& ui, const Document& doc, std::string_view key = "md", int max_level = 3);

// ── Parsing (no UI) ─────────────────────────────────────────────────────────

Document parse(std::string_view source, const Options& options = {});
// Cached parse shared by view(): the same source and options return the same
// document without parsing again.
std::shared_ptr<const Document> parse_cached(std::string_view source, const Options& options = {});
std::vector<Inline> parse_inline(std::string_view source, const Options& options = {});

// Visits every block depth-first (children after their parent).
void walk(const Document& doc, const std::function<void(const Block&, int depth)>& visit);
// GitHub-style anchor slug: "Hello, World!" -> "hello-world".
std::string slug(std::string_view text);
std::string plain_text(const std::vector<Inline>& inlines);
// Flips the task checkbox at `offset` (TaskEvent::offset) in `source`.
bool toggle_task(std::string& source, uint32_t offset, bool checked);
// TeX -> Unicode approximation used for math ("\alpha^2" -> "α²").
std::string tex_to_unicode(std::string_view tex);
// Built-in code tokens for a language id ("cpp", "py", "ts", "rust", …).
std::vector<Token> highlight(std::string_view language, std::string_view code);
// Closes marks left open at the end of a partial (streamed) document, so
// "**bold" renders bold while the closing "**" is still on its way.
std::string repair_stream(std::string_view source);

// ── Streaming ───────────────────────────────────────────────────────────────

// Grows a document chunk by chunk (AI replies). Only the last top-level
// block is parsed again on each append; earlier blocks keep their identity.
class Stream {
public:
    explicit Stream(Options options = {});
    void append(std::string_view chunk);
    void reset(std::string_view source = {});
    [[nodiscard]] const std::string& source() const { return m_source; }
    // The document so far, with open marks repaired.
    [[nodiscard]] std::shared_ptr<const Document> document() const { return m_doc; }

private:
    void reparse_tail();
    Options m_options;
    std::string m_source;
    std::shared_ptr<Document> m_doc;
    size_t m_stable_blocks = 0;   // blocks before the reparsed tail
    uint32_t m_tail_begin = 0;    // source offset where the tail starts
};

// Registry form: the manifest props (see components/markdown/data/component.json).
Props to_props(const ViewProps& props);

} // namespace bamboo::markdown