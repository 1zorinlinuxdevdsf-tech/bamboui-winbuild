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
#include <mutex>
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
// the view that uses the same `key`). In virtualized documents the outline
// resolves anchors through the component's measured anchor map.
Element outline(Ui& ui, const Document& doc, std::string_view key = "md", int max_level = 3);
struct OutlineProps {
    std::string key = "md";
    int max_level = 3;
    std::string active_id{}; // empty = derive from the view's scroll anchor
    bool show_active = true;
    Labels labels{};
    Parts parts{};
};
Element outline(Ui& ui, const Document& doc, const OutlineProps& props);

// ── Parsing (no UI) ─────────────────────────────────────────────────────────

Document parse(std::string_view source, const Options& options = {});
Document parse(std::string_view source, const Options& options,
               const std::vector<MarkdownExtension>& extensions);
// Cached parse shared by view(): the same source and options return the same
// document without parsing again (bounded 48-entry LRU).
std::shared_ptr<const Document> parse_cached(std::string_view source, const Options& options = {});
std::vector<Inline> parse_inline(std::string_view source, const Options& options = {});

// Extension registry. A registry can be kept locally and passed through
// ViewProps::extensions; ExtensionRegistry::global() is the process-wide
// registry used by the free helpers and merged into every parse. Thread-safe;
// snapshots are copied into each parse.
class ExtensionRegistry {
public:
    ExtensionRegistry() = default;
    void add(MarkdownExtension extension);
    void clear();
    [[nodiscard]] std::vector<MarkdownExtension> snapshot() const;
    static ExtensionRegistry& global();

private:
    mutable std::mutex m_mutex;
    std::vector<MarkdownExtension> m_extensions;
};

// Free helpers over ExtensionRegistry::global().
void register_extension(MarkdownExtension extension);
void clear_extensions();
std::vector<MarkdownExtension> registered_extensions();

// Visits every block depth-first (children after their parent).
void walk(const Document& doc, const std::function<void(const Block&, int depth)>& visit);
// GitHub-style anchor slug: "Hello, World!" -> "hello-world". Unicode-aware
// lowercasing; punctuation stripped, whitespace -> '-', duplicates deduped by
// assign_ids during parse.
std::string slug(std::string_view text);
std::string plain_text(const std::vector<Inline>& inlines);
// Flips the task checkbox at `offset` (TaskEvent::offset) in `source`.
bool toggle_task(std::string& source, uint32_t offset, bool checked);
// TeX -> Unicode approximation used for math ("\alpha^2" -> "α²").
std::string tex_to_unicode(std::string_view tex);
// True when a formula benefits from the native stacked fallback (fractions,
// square roots, matrices, environments).
bool tex_has_structure(std::string_view tex);
// Built-in code tokens for a language id ("cpp", "py", "ts", "rust", …).
std::vector<Token> highlight(std::string_view language, std::string_view code);
// Closes marks left open at the end of a partial (streamed) document, so
// "**bold" renders bold while the closing "**" is still on its way.
std::string repair_stream(std::string_view source);

// ── Streaming ───────────────────────────────────────────────────────────────

// Grows a document chunk by chunk (AI replies). Only the last top-level
// block is parsed again on each append; earlier blocks keep their identity
// and are not deep-copied while the previous snapshot is released. Open
// frontmatter from byte 0 keeps the whole document reparsed until closed.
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
    bool m_open_frontmatter = false;
};

// ── Incremental edit / export / search ──────────────────────────────────────

struct Edit {
    uint32_t begin = 0; // byte offset in source
    uint32_t end = 0;   // exclusive end in source
    std::string text{};
};

// Applies a byte-range edit to a host-owned source buffer. Returns false when
// the range is out of bounds (and leaves the source untouched).
bool apply_edit(std::string& source, const Edit& edit);
// Transaction = a set of non-overlapping edits expressed against the original
// source; applied back-to-front so offsets stay valid. Returns false and leaves
// the source untouched on any invalid/overlapping edit.
struct EditTransaction {
    std::vector<Edit> edits{};
};
bool apply_transaction(std::string& source, const EditTransaction& transaction);
// Convenience edits for block-level Live Preview / host keymaps.
Edit delete_block_edit(const Block& block);
Edit split_block_edit(const Block& block, uint32_t at, std::string_view separator = "\n\n");
// Incremental reparse: keeps the unchanged top-level prefix when the edit is
// outside frontmatter/global reference definitions, reparses the affected
// suffix otherwise. The returned document has exact ranges into `source`.
Document reparse(const Document& previous, std::string_view source, const Edit& edit);

enum class OutputFormat : uint8_t { Markdown, Html, Plain };
// Serialize the document tree (not the original source). Useful for copy-as,
// clipboard formats, tests and export. HTML escapes text and validates hrefs.
std::string to_markdown(const Document& doc);
std::string to_html(const Document& doc);
std::string export_document(const Document& doc, OutputFormat format);

struct SearchOptions {
    bool case_sensitive = false;
    bool whole_word = false;
    size_t max_matches = 1000;
};
struct SearchMatch {
    SourceRange range{};
    std::string text{};
    int block_index = -1;
    std::string context{};
};
std::vector<SearchMatch> search(const Document& doc, std::string_view query,
                                const SearchOptions& options = {});

// ── Security / paths ────────────────────────────────────────────────────────

// Validates a link href against a scheme policy (rejects javascript:/vbscript:
// and unknown schemes unless allowed). Relative/anchor/wiki/tag targets pass.
bool is_safe_url(std::string_view href, const SecurityOptions& policy = {});
// Lexically joins base + src, rejects NUL bytes and (when sandboxed) `..`
// traversal escaping the base directory. Returns empty on rejection.
std::string resolve_sandbox_path(std::string_view base_path, std::string_view src,
                                 const SecurityOptions& policy = {});

// ── Anchors / navigation ────────────────────────────────────────────────────

// Scrolls the view named `key` to a heading id, using the live node when
// mounted or the measured anchor map in virtualized documents. Used by
// outline() and link handlers.
bool scroll_to_anchor(Ui& ui, std::string_view key, std::string_view id, float margin = 8.0f);
// Clears the bounded virtual height/anchor caches (tests and theme resets).
void clear_virtual_cache();

// Registry form: the manifest props (see components/markdown/data/component.json).
Props to_props(const ViewProps& props);

} // namespace bamboo::markdown
