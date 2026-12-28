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
#include <bamboo/components/code_editor/SyntaxProvider.hpp>
#include <bamboo/components/markdown/MarkdownDocument.hpp>
#include <bamboo/ui/color.hpp>
#include <bamboo/ui/element.hpp>
#include <bamboo/ui/style.hpp>

#include <array>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace bamboo {
class Ui;
} // namespace bamboo

namespace bamboo::markdown {

// Token colors for fenced code. Every field is transparent by default: an
// invisible color keeps the built-in palette for that token, which is already
// light/dark aware. Set only the ones the app wants to brand.
struct SyntaxColors {
    Color keyword = colors::transparent;
    Color type = colors::transparent;
    Color function = colors::transparent;
    Color string = colors::transparent;
    Color number = colors::transparent;
    Color comment = colors::transparent;
    Color constant = colors::transparent;
    Color op = colors::transparent;
    Color punctuation = colors::transparent;
    Color property = colors::transparent;
    Color tag = colors::transparent;
    Color attribute = colors::transparent;
    Color inserted = colors::transparent;
    Color deleted = colors::transparent;
    Color heading = colors::transparent;
};

// Reading typography. Zero sizes and transparent colors resolve from the
// current Theme, so a view with no settings already matches the app.
struct Typography {
    float size = 0.0f;           // body text; 0 = theme.font_size
    float line_height = 1.6f;    // body leading
    float block_gap = 0.0f;      // space between blocks; 0 = 0.85 x size
    std::array<float, 6> heading_scale{2.0f, 1.55f, 1.3f, 1.12f, 1.0f, 0.92f};
    FontWeight heading_weight = FontWeight::SemiBold;
    // Precise numeric heading weight (CSS 1..1000); 0 = use heading_weight.
    float heading_weight_num = 0.0f;
    std::string font_family{};          // empty = app default
    std::string code_family = "monospace";
    float code_scale = 0.9f;     // code size relative to body
    float max_width = 0.0f;      // readable measure (e.g. 720); 0 = fill

    Color text = colors::transparent;
    Color muted = colors::transparent;
    Color heading = colors::transparent;
    Color link = colors::transparent;
    Color border = colors::transparent;
    Color code_bg = colors::transparent;
    Color mark_bg = colors::transparent;   // ==highlight==
    Color tag_bg = colors::transparent;    // #tag chip
    Color quote_bar = colors::transparent;
    Color search_bg = colors::transparent; // search match background
    Color table_header_bg = colors::transparent;

    SyntaxColors syntax{};
};

// Per-part styling hooks, applied after the defaults. Each receives the
// Element of that part and may change anything on it.
using PartFn = std::function<void(Element&)>;
struct Parts {
    PartFn document;
    PartFn paragraph;
    std::array<PartFn, 6> heading{};   // heading[0] = h1
    PartFn heading_permalink;          // the copied-anchor glyph appended to headings
    PartFn quote;
    PartFn callout;                    // every callout box
    PartFn callout_head;               // callout header row (icon + title + chevron)
    PartFn callout_icon;               // callout icon box
    PartFn callout_title;              // callout title text
    std::map<std::string, PartFn, std::less<>> callout_type; // "warning", "tip", ...
    PartFn container;                  // ::: containers
    PartFn definition;                 // definition list / term
    PartFn details;                    // <details> box
    PartFn code_block;                 // the framed box
    PartFn code_header;                // language label + copy button row
    PartFn code_body;                  // the scrollable code body
    PartFn math_block;
    PartFn list;
    PartFn list_item;
    PartFn list_marker;                // bullet / number / checkbox cell
    PartFn table;
    PartFn table_row;
    PartFn table_header;
    PartFn table_caption;
    PartFn table_header_cell;
    PartFn table_cell;
    PartFn rule;
    PartFn image;
    PartFn image_caption;
    PartFn footnote_ref;
    PartFn footnote_item;
    PartFn footnotes;                  // the section at the end
    PartFn properties;                 // frontmatter box
    PartFn property_key;
    PartFn property_value;
    PartFn toc;                        // [TOC] block
};

enum class LinkKind : uint8_t {
    External, // http(s), mailto, file paths…
    Anchor,   // #heading-slug inside the document
    Wiki,     // [[note]] / [[note#heading|alias]]
    Footnote, // a reference to a footnote, or the back link from it
    Tag,      // #tag
};

struct LinkEvent {
    LinkKind kind = LinkKind::External;
    std::string href{};    // as written (wiki: "note#heading")
    std::string target{};  // wiki: note name; anchor/footnote: the slug/label; tag: the tag
    std::string fragment{}; // wiki: heading after '#', empty otherwise
    std::string title{};   // markdown link/image title when present
    bool safe = true;      // validated against SecurityOptions (false for javascript: etc.)
};

struct TaskEvent {
    bool checked = false;   // the new state the user asked for
    uint32_t offset = 0;    // byte offset of the ' '/'x' in the source
    std::string text{};     // the item's text, for logging/undo labels
    uint64_t block_id = 0;  // stable id of the owning list item
};

struct CodeBlockInfo {
    std::string language{};
    std::string code{};
    SourceRange range{};
};

// One colored span of a highlighted code block (byte offsets into the code).
enum class TokenKind : uint8_t {
    Plain, Keyword, Type, Function, String, Number, Comment, Constant,
    Operator, Punctuation, Property, Tag, Attribute, Inserted, Deleted, Heading,
};
struct Token {
    uint32_t begin = 0;
    uint32_t end = 0;
    TokenKind kind = TokenKind::Plain;
};

// Streaming caret / indicator style. The indicator is painted as an overlay
// anchored after the last wrapped line of the final text block, so it never
// enters text layout, wrapping, selection or copy.
enum class StreamingCaretMode : uint8_t {
    Block, // default block glyph (▍) tinted with streaming_color/theme.primary
    None,  // no visible indicator while streaming
    Svg,   // custom SVG from streaming_svg
};

// Localized UI strings. A host that translates the component sets the fields
// or installs Labels::translate, which receives (key, English fallback) and
// wins over every field. No label is hardcoded in the renderer.
struct Labels {
    std::string copy{"Copy"};
    std::string copied{"Copied"};
    std::string copy_table{"Copy table"};
    std::string copy_math{"Copy math"};
    std::string copy_markdown{"Copy as Markdown"};
    std::string copy_html{"Copy as HTML"};
    std::string copy_plain{"Copy as plain text"};
    std::string properties{"Properties"};
    std::string footnotes{"Footnotes"};
    std::string details{"Details"};
    std::string code{"code"};
    std::string outline{"Outline"};
    std::string toc{"Contents"};
    std::string image_unavailable{"Image unavailable"};
    std::string image_loading{"Loading image…"};
    std::string image_blocked{"Image blocked by policy"};
    std::string footnote_back{"Back to reference"};
    std::string edit_block{"Edit block"};
    std::string task_checkbox{"Toggle task"};
    std::function<std::string(std::string_view key, std::string_view fallback)> translate;
};

// URL policy for link clicks and image sources. The parser never opens
// anything; this policy tells the built-in navigation and image renderer
// which schemes may be used. Hosts can also call markdown::is_safe_url().
struct SecurityOptions {
    bool allow_external_links = true;
    bool allow_file_links = true;
    bool allow_data_links = false;
    bool allow_javascript_links = false;
    bool sandbox_base_path = true; // relative images cannot escape base_path
    std::vector<std::string> allowed_schemes{"http", "https", "mailto", "tel"};
};

// Image loading policy. Remote URLs and data: URLs are never fetched or
// decoded on the UI thread by the built-in renderer: a host installs
// image_loader (which may return Pending and repaint when ready) or receives a
// safe placeholder honoring the configured size limits.
struct ImageLimits {
    bool allow_local_files = true;
    bool allow_svg = true;
    bool allow_remote = false;
    bool allow_data = true;
    size_t max_file_bytes = 16u * 1024u * 1024u;
    size_t max_data_bytes = 4u * 1024u * 1024u;
    int max_width = 8192;
    int max_height = 8192;
    int max_pixels = 64 * 1024 * 1024;
};

struct ImageRequest {
    std::string src{};           // original markdown src
    std::string resolved_path{}; // sandboxed path when local
    bool remote = false;
    bool data = false;
    bool file = false;
};

struct ImageResult {
    enum class Status : uint8_t { Pending, Ready, Error, Unsupported };
    Status status = Status::Error;
    // Exactly one payload is used when Ready: a local path rendered by the
    // core image cache, inline SVG markup, or an RGBA8 pixel buffer.
    std::string path{};
    std::string svg{};
    std::shared_ptr<const std::vector<uint8_t>> rgba{};
    int width = 0;
    int height = 0;
    std::string error{};
};

using ImageLoader = std::function<ImageResult(const ImageRequest&)>;

// Extension API. Rules are data callbacks registered per MarkdownExtension;
// nothing knows specific tool/language names at compile time.
struct InlineRuleContext {
    const Options& options;
    const std::map<std::string, std::pair<std::string, std::string>, std::less<>>* references = nullptr;
    uint32_t base_offset = 0;
    int depth = 0;
};
using InlineRuleFn = std::function<bool(std::string_view source, size_t pos,
                                        const InlineRuleContext& cx, Inline& out,
                                        size_t& consumed)>;
struct InlineRule {
    std::string name{};
    InlineRuleFn match{};
};

struct BlockRuleContext {
    const Options& options;
    std::string_view source{};
    int depth = 0;
    int max_depth = 32;
};
// Receives the current line (without trailing newline), its byte offset and
// how many subsequent lines it may consume. On success append blocks to out
// and set consumed_lines >= 1.
using BlockRuleFn = std::function<bool(std::string_view line, uint32_t line_offset,
                                       const BlockRuleContext& cx,
                                       std::vector<Block>& out,
                                       size_t& consumed_lines)>;
struct BlockRule {
    std::string name{};
    BlockRuleFn match{};
};

struct MathInfo {
    std::string tex{};
    bool block = false;
};

struct MarkdownExtension {
    std::string name{};
    std::vector<InlineRule> inline_rules{};
    std::vector<BlockRule> block_rules{};
    // Fence renderers by language id (merged with ViewProps::render_code).
    std::map<std::string, std::function<Element(Ui&, const CodeBlockInfo&)>, std::less<>> fence_renderers{};
    // Replaces the built-in highlighter (merged with ViewProps::highlighter).
    std::function<std::vector<Token>(std::string_view language, std::string_view code)> highlighter{};
    // Data-driven shortcode additions/overrides.
    std::map<std::string, std::string, std::less<>> emoji{};
    // Runs after parsing, depth-first document transformations included.
    std::vector<std::function<void(Document&)>> postprocessors{};
    // Extra labels merged over ViewProps::labels.
    Labels labels{};
};

struct ViewProps {
    std::string source{};
    // Use an already parsed document instead of `source` (shared_ptr keeps a
    // streamed document alive across frames without copying it).
    std::shared_ptr<const Document> document{};
    Options options{};
    Typography typography{};
    Parts parts{};
    Labels labels{};

    // Namespaces state (folds, copy feedback, task overrides), anchors and
    // scroll keys. Two views on screen need two keys.
    std::string key = "md";

    bool selectable = true;     // text selection across blocks
    bool streaming = false;     // repair unclosed marks at the end + streaming state
    StreamingCaretMode streaming_caret = StreamingCaretMode::Block;
    std::string streaming_svg{};      // custom SVG when streaming_caret == Svg
    float streaming_svg_width = 0.0f; // 0 = derive from height / size
    float streaming_svg_height = 0.0f;// 0 = derive from width / size
    Color streaming_color = colors::transparent; // transparent = theme.primary
    bool scroll = false;        // wrap the document in its own vertical scroll viewport
    bool copy_button = true;    // code blocks get a Copy button
    bool line_numbers = false;  // code block gutters
    bool highlight = true;      // built-in code highlighting
    bool show_properties = true; // render frontmatter as a properties box
    bool footnotes_section = true;
    // Callout header icons. false hides the leading icon on every callout;
    // leave it true to use the built-in vector icons or resolve_callout_icon.
    bool callout_icons = true;
    // Per-type callout icon override. When set it is consulted for every
    // callout type instead of the built-in icon table: return a raw
    // "<svg ...>…</svg>" string (tinted with the callout accent), a short
    // glyph string, or an empty string to render that callout without an
    // icon. Called only when callout_icons is true.
    std::function<std::string(std::string_view type)> resolve_callout_icon;
    float code_max_height = 0.0f; // > 0 scrolls long code blocks
    int embed_depth = 3;          // ![[note]] recursion limit
    bool code_wrap = false;       // wrap long code lines instead of horizontal scroll
    bool math_typeset = true;     // native stacked fallback for fractions/matrices
    bool heading_permalinks = false; // append a clickable # anchor glyph to headings
    bool show_footnote_backrefs = true;
    bool show_outline_active = true;
    bool properties_editable = false;
    std::function<void(std::string_view key, std::string_view value)> on_property_change;

    // Bump to invalidate virtualization caches when custom Parts/hooks
    // change layout in a way the style hash cannot see (e.g. captured data).
    uint64_t style_version = 0;

    // Search inside the document: matching text gets a highlight background.
    std::string search_query{};
    bool search_case_sensitive = false;
    bool search_highlight = true;

    // Block virtualization for long documents. The first frame builds every
    // block to measure exact heights; after that only the blocks around the
    // viewport are built, over spacers. Requires scroll, a source (not a
    // pre-parsed document), the viewport size, and editing off.
    bool virtualize = false;
    float virtual_width = 0.0f;   // content width of the viewport (px)
    float virtual_height = 0.0f;  // viewport height (px)
    float virtual_overscan = 400.0f; // px built above and below the viewport

    // In-place editing. The markdown source stays the truth: clicking a
    // top-level block opens its raw slice in a text field and Esc returns to
    // the rich view. Every keystroke calls on_edit with the byte range of the
    // block (in the current source) and its new text; the host splices it into
    // its own buffer and the next frame parses it. Without on_edit, editing
    // is a no-op.
    bool editing = false;
    // Block-level Live Preview: the same source-first editor, with the active
    // block revealing its marks and every other block rendered rich (conceal).
    bool live_preview = false;
    // Hint shown above the document while editing is enabled. Empty hides it.
    std::string edit_hint = "Click a block to edit it";
    std::string edit_hint_active = "Editing source · Esc to return to the view";
    std::function<void(uint32_t begin, uint32_t end, std::string_view text)> on_edit;

    // Every link click. Return true when handled; false falls back to the
    // built-in behavior (anchors and footnotes scroll, external URLs open in
    // the system browser, wiki links and tags do nothing).
    std::function<bool(const LinkEvent&)> on_link;
    // A task checkbox was clicked. Without a handler the view keeps the toggle
    // itself (in Ui state), which is enough for read-only documents.
    std::function<void(const TaskEvent&)> on_task_toggle;
    // Maps an image src (relative path, vault name…) to a file path. Default:
    // relative paths resolve against `base_path`.
    std::function<std::string(std::string_view src)> resolve_image;
    std::string base_path{};
    SecurityOptions security{};
    ImageLimits image_limits{};
    ImageLoader image_loader;
    // ![[note]] embeds: return the note's markdown, or nullopt to show a link.
    std::function<std::optional<std::string>(std::string_view target)> resolve_embed;
    // Fenced blocks by language: draw them yourself (mermaid, charts, …).
    std::map<std::string, std::function<Element(Ui&, const CodeBlockInfo&)>, std::less<>> render_code;
    // Replaces the built-in highlighter (tree-sitter, LSP tokens…).
    std::function<std::vector<Token>(std::string_view language, std::string_view code)> highlighter;
    // Optional code_editor syntax provider; when present its grammars are
    // tokenized through tree-sitter before falling back to ViewProps::highlighter
    // or the built-in lexer.
    const code_editor::SyntaxProvider* syntax_provider = nullptr;
    // Math renderer: inline and block TeX. When absent, simple expressions
    // fall back to tex_to_unicode and structured block formulas to the native
    // stacked fallback.
    std::function<Element(Ui&, const MathInfo&)> render_math;
    // Extra syntax extensions (merged with the global registry and built-ins).
    std::vector<MarkdownExtension> extensions;
};

} // namespace bamboo::markdown
