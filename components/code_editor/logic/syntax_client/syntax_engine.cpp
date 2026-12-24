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

#include "syntax_engine.hpp"


#include <algorithm>
#include <numeric>
#include <functional>
#include <cstring>
#include <map>
#include <mutex>
#include <tuple>

namespace bamboo::code_editor::logic {

namespace {

TSPoint advance_point(TSPoint point, std::string_view segment) {
    for (char c : segment) {
        if (c == '\n') {
            point.row += 1;
            point.column = 0;
        } else {
            point.column += 1;
        }
    }
    return point;
}

TSPoint point_at(EditorBuffer& buffer, uint32_t offset) {
    const uint32_t line = buffer.line_of_offset(offset);
    return TSPoint{line, buffer.column_of_offset(offset)};
}

const char* read_payload(void* payload, uint32_t byte_index, TSPoint position,
                         uint32_t* bytes_read) {
    (void)position;
    const auto* text = static_cast<const std::string*>(payload);
    if (byte_index >= text->size()) {
        *bytes_read = 0;
        return "";
    }
    *bytes_read = uint32_t(text->size() - byte_index);
    return text->data() + byte_index;
}

// Compiled tree-sitter queries are immutable and tied to the language, not
// to one editor. Keep one copy per (language, kind, source) for the process so
// opening a second file never recompiles the same highlights/folds query.
using QueryKey = std::tuple<const TSLanguage*, std::string, std::string>;

std::mutex& query_cache_mutex() {
    static std::mutex mutex;
    return mutex;
}

std::map<QueryKey, TSQuery*>& query_cache() {
    static std::map<QueryKey, TSQuery*> cache;
    return cache;
}

TSQuery* cached_query(const TSLanguage* language, std::string_view kind,
                      const std::string& source) {
    if (!language) return nullptr;
    std::lock_guard<std::mutex> lock(query_cache_mutex());
    auto& cache = query_cache();
    QueryKey key{language, std::string(kind), source};
    const auto found = cache.find(key);
    if (found != cache.end()) return found->second;

    uint32_t error_offset = 0;
    TSQueryError error_code = TSQueryErrorNone;
    TSQuery* query = ts_query_new(language, source.data(), uint32_t(source.size()),
                                  &error_offset, &error_code);
    (void)error_offset;
    (void)error_code;
    cache.emplace(std::move(key), query); // a malformed query is cached as null
    return query;
}

// The outermost recovery ERROR often starts on an arbitrary earlier token.
// Its first error/missing descendant is the token the user actually got wrong,
// which is the position LSP-style diagnostics should point at.
TSNode first_error_leaf(TSNode node) {
    const uint32_t count = ts_node_child_count(node);
    for (uint32_t i = 0; i < count; ++i) {
        const TSNode child = ts_node_child(node, i);
        if (ts_node_has_error(child)) return first_error_leaf(child);
    }
    return node;
}

// Tree-sitter represents both hard syntax errors (ERROR nodes) and recoverable
// missing tokens (MISSING nodes). Collect the leaves so the Problems panel has
// a small, precise range per issue instead of one giant root error.
void collect_syntax_issues(TSNode node, std::vector<SyntaxIssue>& out, int depth) {
    if (out.size() >= 200 || depth > 64) return;
    if (ts_node_is_missing(node)) {
        SyntaxIssue issue;
        issue.start_offset = ts_node_start_byte(node);
        issue.end_offset = ts_node_end_byte(node);
        const TSPoint start = ts_node_start_point(node);
        const TSPoint end = ts_node_end_point(node);
        issue.start_line = start.row;
        issue.start_column = start.column;
        issue.end_line = end.row;
        issue.end_column = end.column;
        issue.message = std::string("Missing '") + ts_node_type(node) + "'";
        out.push_back(std::move(issue));
        return;
    }
    if (ts_node_is_error(node)) {
        // Report the OUTERMOST error node once, but point at its first real
        // error/missing token. Descending into all leaves would turn one typo
        // into dozens of problems; using the wrapper's start can point at an
        // unrelated earlier line.
        const TSNode leaf = first_error_leaf(node);
        SyntaxIssue issue;
        const TSPoint start = ts_node_start_point(leaf);
        const TSPoint end = ts_node_end_point(leaf);
        issue.start_offset = ts_node_start_byte(leaf);
        issue.start_line = start.row;
        issue.start_column = start.column;
        if (end.row == start.row) {
            issue.end_offset = ts_node_end_byte(leaf);
            issue.end_line = end.row;
            issue.end_column = end.column;
        } else {
            issue.end_offset = issue.start_offset + 1;
            issue.end_line = start.row;
            issue.end_column = start.column + 1;
        }
        issue.message = ts_node_is_missing(leaf)
                            ? std::string("Missing '") + ts_node_type(leaf) + "'"
                            : "Syntax error";
        out.push_back(std::move(issue));
        return;
    }
    if (!ts_node_has_error(node)) return;
    const uint32_t count = ts_node_child_count(node);
    for (uint32_t i = 0; i < count; ++i) {
        collect_syntax_issues(ts_node_child(node, i), out, depth + 1);
    }
}

// One malformed statement produces an ERROR plus several MISSING leaves. For
// the Problems panel that is noise: merge all issues that start on the same
// line into one range, preferring the generic "Syntax error" message.
void merge_issues_by_line(std::vector<SyntaxIssue>& issues) {
    std::sort(issues.begin(), issues.end(),
              [](const SyntaxIssue& a, const SyntaxIssue& b) {
                  if (a.start_line != b.start_line) return a.start_line < b.start_line;
                  return a.start_column < b.start_column;
              });
    std::vector<SyntaxIssue> merged;
    for (const SyntaxIssue& issue : issues) {
        if (!merged.empty() && merged.back().start_line == issue.start_line) {
            SyntaxIssue& into = merged.back();
            if (issue.start_column < into.start_column) {
                into.start_column = issue.start_column;
                into.start_offset = issue.start_offset;
            }
            if (issue.end_line > into.end_line ||
                (issue.end_line == into.end_line && issue.end_column > into.end_column)) {
                into.end_line = issue.end_line;
                into.end_column = issue.end_column;
                into.end_offset = issue.end_offset;
            }
            if (into.message.rfind("Missing", 0) == 0 && issue.message == "Syntax error") {
                into.message = issue.message;
            }
        } else {
            merged.push_back(issue);
        }
    }
    issues = std::move(merged);
}

} // namespace

SyntaxEngine::~SyntaxEngine() { reset_parser(); }

void SyntaxEngine::reset_parser() {
    // Queries live in the process-wide cache; this engine only drops its
    // references to them.
    highlights_ = indent_ = folds_ = tags_ = nullptr;
    issues_.clear();
    symbols_cache_.clear();
    symbols_revision_ = UINT32_MAX;
    indent_spans_cache_.clear();
    indent_spans_revision_ = UINT32_MAX;
    if (tree_) ts_tree_delete(tree_);
    if (parser_) ts_parser_delete(parser_);
    tree_ = nullptr;
    parser_ = nullptr;
    language_ = nullptr;
    parsed_revision_ = UINT32_MAX;
    parsed_serial_ = UINT32_MAX;
}

void SyntaxEngine::set_provider(const SyntaxProvider* provider, std::string lang_id) {
    if (provider_ == provider && lang_id_ == lang_id) return;
    reset_parser();
    provider_ = provider;
    lang_id_ = std::move(lang_id);
    config_ = LangConfig{};
    if (!provider_ || lang_id_.empty() || lang_id_ == "none") return;
    config_ = provider_->config_for(lang_id_);
    GrammarHandle grammar = provider_->grammar_for(lang_id_);
    if (!grammar) return;
    language_ = static_cast<const TSLanguage*>(grammar.parser);
    parser_ = ts_parser_new();
    if (!parser_ || !ts_parser_set_language(parser_, language_)) {
        reset_parser();
        language_ = nullptr;
        return;
    }
    // Compile eagerly: the decoration registry decides from has_*() right
    // after set_provider, before the first parse.
    highlights_ = compile_query("highlights");
    indent_ = compile_query("indent");
    folds_ = compile_query("folds");
    tags_ = compile_query("tags");
}

TSQuery* SyntaxEngine::compile_query(std::string_view kind) {
    if (!provider_ || !language_) return nullptr;
    auto source = provider_->query_for(lang_id_, kind);
    if (!source || source->empty()) return nullptr;
    // null when the host query is malformed for this grammar: decoration
    // simply stays off. The cache also remembers nulls.
    return cached_query(language_, kind, *source);
}

void SyntaxEngine::on_buffer_changed(EditorBuffer& buffer) {
    if (!has_parser()) return;
    if (parsed_revision_ == buffer.revision()) return;

    const std::string& text = buffer.text();
    TSInput input{};
    input.payload = const_cast<std::string*>(&text);
    input.read = read_payload;
    input.encoding = TSInputEncodingUTF8;

    // last_edit() describes only the most recent buffer edit. When the host
    // coalesced several edits into this parse (fast typing, paste, compound
    // undo), applying just the last one leaves the old tree misaligned and
    // tree-sitter invents ERROR nodes all over the file. Fall back to a full
    // parse in that case; exactly-one-edit keeps the incremental fast path.
    const bool incremental =
        tree_ != nullptr && parsed_serial_ != UINT32_MAX &&
        buffer.last_edit_valid() && buffer.edit_serial() == parsed_serial_ + 1;
    TSTree* old_tree = incremental ? tree_ : nullptr;
    if (old_tree != nullptr) {
        const EditRecord& edit = buffer.last_edit();
        const uint32_t old_end = edit.pos + uint32_t(edit.removed.size());
        if (old_end <= text.size() + edit.removed.size()) {
            TSPoint start_point = point_at(buffer, edit.pos);
            TSInputEdit ts_edit{};
            ts_edit.start_byte = edit.pos;
            ts_edit.old_end_byte = old_end;
            ts_edit.new_end_byte = edit.pos + uint32_t(edit.inserted.size());
            ts_edit.start_point = start_point;
            ts_edit.old_end_point = advance_point(start_point, edit.removed);
            ts_edit.new_end_point = advance_point(start_point, edit.inserted);
            ts_tree_edit(old_tree, &ts_edit);
        }
    }
    TSTree* fresh = ts_parser_parse(parser_, old_tree, input);
    if (old_tree) ts_tree_delete(old_tree);
    parsed_serial_ = buffer.edit_serial();
    tree_ = fresh;
    issues_.clear();
    if (tree_) {
        collect_syntax_issues(ts_tree_root_node(tree_), issues_, 0);
        merge_issues_by_line(issues_);
    }

    if (!highlights_) highlights_ = compile_query("highlights");
    if (!indent_) indent_ = compile_query("indent");
    if (!folds_) folds_ = compile_query("folds");
    if (!tags_) tags_ = compile_query("tags");
    parsed_revision_ = buffer.revision();
}

std::vector<SyntaxEngine::CaptureSpan> SyntaxEngine::run_query(TSQuery* query,
                                                               uint32_t start,
                                                               uint32_t end) const {
    std::vector<CaptureSpan> spans;
    if (!query || !tree_) return spans;
    TSQueryCursor* cursor = ts_query_cursor_new();
    ts_query_cursor_set_byte_range(cursor, start, end);
    ts_query_cursor_exec(cursor, query, ts_tree_root_node(tree_));
    TSQueryMatch match{};
    while (ts_query_cursor_next_match(cursor, &match)) {
        for (uint32_t i = 0; i < match.capture_count; ++i) {
            const TSQueryCapture& capture = match.captures[i];
            uint32_t name_len = 0;
            const char* name = ts_query_capture_name_for_id(query, capture.index, &name_len);
            if (!name) continue;
            spans.push_back({ts_node_start_byte(capture.node), ts_node_end_byte(capture.node),
                             name});
        }
    }
    ts_query_cursor_delete(cursor);
    return spans;
}


std::vector<SyntaxEngine::DocumentSymbolInfo> SyntaxEngine::document_symbols(
    EditorBuffer& buffer) const {
    if (!tree_) return {};
    if (symbols_revision_ == parsed_revision_) return symbols_cache_;

    symbols_cache_.clear();
    const std::string& text = buffer.text();
    auto fill_lines = [&](DocumentSymbolInfo& sym) {
        sym.start_line = buffer.line_of_offset(sym.start_offset);
        sym.end_line = sym.end_offset > sym.start_offset
                           ? buffer.line_of_offset(sym.end_offset - 1)
                           : sym.start_line;
    };
    auto node_text = [&](TSNode node) {
        return text.substr(ts_node_start_byte(node),
                           ts_node_end_byte(node) - ts_node_start_byte(node));
    };

    if (tags_) {
        TSQueryCursor* cursor = ts_query_cursor_new();
        ts_query_cursor_exec(cursor, tags_, ts_tree_root_node(tree_));
        TSQueryMatch match{};
        while (ts_query_cursor_next_match(cursor, &match)) {
            TSNode definition{};
            bool have_definition = false;
            std::string kind;
            TSNode name_node{};
            bool have_name = false;
            for (uint32_t i = 0; i < match.capture_count; ++i) {
                const TSQueryCapture& capture = match.captures[i];
                uint32_t name_len = 0;
                const char* capture_name =
                    ts_query_capture_name_for_id(tags_, capture.index, &name_len);
                if (!capture_name) continue;
                const std::string_view capture_view(capture_name, name_len);
                if (capture_view.rfind("definition.", 0) == 0) {
                    definition = capture.node;
                    have_definition = true;
                    kind = std::string(capture_view.substr(11));
                } else if (capture_view == "name" && !have_name) {
                    name_node = capture.node;
                    have_name = true;
                }
            }
            if (!have_definition) continue;
            DocumentSymbolInfo sym;
            sym.kind = kind;
            sym.start_offset = ts_node_start_byte(definition);
            sym.end_offset = ts_node_end_byte(definition);
            if (have_name) {
                sym.name = node_text(name_node);
            } else if (TSNode child = ts_node_child_by_field_name(definition, "name", 4);
                       !ts_node_is_null(child)) {
                sym.name = node_text(child);
            }
            if (sym.name.empty()) continue;
            fill_lines(sym);
            symbols_cache_.push_back(std::move(sym));
        }
        ts_query_cursor_delete(cursor);
    } else {
        // Generic fallback: any node with a `name` field whose type looks
        // declaration-like. Covers grammars without a tags query.
        std::function<void(TSNode)> walk = [&](TSNode node) {
            TSNode name_child = ts_node_child_by_field_name(node, "name", 4);
            if (!ts_node_is_null(name_child)) {
                const std::string type = ts_node_type(node);
                auto has = [&](const char* needle) {
                    return type.find(needle) != std::string::npos;
                };
                std::string kind;
                if (has("class")) kind = "class";
                else if (has("struct")) kind = "struct";
                else if (has("interface")) kind = "interface";
                else if (has("enum")) kind = "enum";
                else if (has("method")) kind = "method";
                else if (has("function") || has("constructor")) kind = "function";
                else if (has("module") || has("namespace")) kind = "module";
                if (!kind.empty()) {
                    DocumentSymbolInfo sym;
                    sym.kind = kind;
                    sym.name = node_text(name_child);
                    sym.start_offset = ts_node_start_byte(node);
                    sym.end_offset = ts_node_end_byte(node);
                    if (!sym.name.empty()) {
                        fill_lines(sym);
                        symbols_cache_.push_back(std::move(sym));
                    }
                }
            }
            const uint32_t children = ts_node_child_count(node);
            for (uint32_t i = 0; i < children; ++i) {
                walk(ts_node_child(node, i));
            }
        };
        walk(ts_tree_root_node(tree_));
    }

    std::stable_sort(symbols_cache_.begin(), symbols_cache_.end(),
                     [](const DocumentSymbolInfo& a, const DocumentSymbolInfo& b) {
                         return a.start_offset < b.start_offset;
                     });
    symbols_revision_ = parsed_revision_;
    return symbols_cache_;
}

std::vector<SyntaxEngine::CaptureSpan> SyntaxEngine::highlights_in(uint32_t start,
                                                                   uint32_t end) const {
    return run_query(highlights_, start, end);
}

std::vector<std::pair<uint32_t, uint32_t>> SyntaxEngine::folds_in(uint32_t start,
                                                                  uint32_t end) const {
    std::vector<std::pair<uint32_t, uint32_t>> ranges;
    for (const CaptureSpan& span : run_query(folds_, start, end)) {
        if (span.name == "fold") ranges.push_back({span.start, span.end});
    }
    std::sort(ranges.begin(), ranges.end());
    return ranges;
}

std::vector<uint32_t> SyntaxEngine::indent_unit_boundaries(std::string_view prefix,
                                                           std::string_view unit) {
    size_t space_unit = 4;
    if (!unit.empty() && unit.find_first_not_of(' ') == std::string_view::npos) {
        space_unit = unit.size();
    }
    std::vector<uint32_t> boundaries;
    size_t spaces = 0;
    for (size_t i = 0; i < prefix.size(); ++i) {
        if (prefix[i] == '\t') {
            boundaries.push_back(uint32_t(i + 1));
            spaces = 0;
        } else if (prefix[i] == ' ') {
            if (++spaces >= space_unit) {
                boundaries.push_back(uint32_t(i + 1));
                spaces = 0;
            }
        } else {
            break;
        }
    }
    return boundaries;
}

int SyntaxEngine::whitespace_indent_units(std::string_view prefix, std::string_view unit) {
    return int(indent_unit_boundaries(prefix, unit).size());
}

std::vector<int> SyntaxEngine::indent_levels(uint32_t first_line, uint32_t last_line,
                                             EditorBuffer& buffer) const {
    std::vector<int> levels;
    const size_t count = last_line > first_line ? last_line - first_line : 0;
    levels.assign(count, 0);
    if (count == 0) return levels;

    const uint32_t range_start = buffer.line_start(first_line);
    const uint32_t range_end =
        last_line > 0 ? buffer.line_end(last_line - 1) : range_start;

    // Infer the space unit from the window itself (gcd of all-space
    // indents): configured units are wrong often enough (4 everywhere)
    // that counting with them miscounts 2-space files.
    size_t space_unit = 4;
    if (!config_.indent_unit.empty() &&
        config_.indent_unit.find_first_not_of(' ') == std::string::npos) {
        space_unit = config_.indent_unit.size();
    }
    {
        size_t g = 0;
        const std::string& text_all = buffer.text();
        for (uint32_t line = first_line; line < last_line; ++line) {
            const uint32_t s = buffer.line_start(line);
            const uint32_t e = buffer.line_end(line);
            size_t len = 0;
            while (s + len < e && text_all[s + len] == ' ') ++len;
            const bool all_spaces = s + len == e || text_all[s + len] != '\t';
            if (all_spaces && len > 0) g = std::gcd(g, len);
        }
        if (g > 0) space_unit = g;
    }
    const std::string unit_string(space_unit, ' ');

    auto whitespace_units = [&](uint32_t line) {
        const uint32_t start = buffer.line_start(line);
        const uint32_t end = buffer.line_end(line);
        const std::string& text = buffer.text();
        uint32_t i = start;
        while (i < end && (text[i] == ' ' || text[i] == '\t')) ++i;
        return whitespace_indent_units(std::string_view(text).substr(start, i - start),
                                       unit_string);
    };

    if (!indent_) {
        // Fallback: leading-whitespace depth in whole indent units.
        for (uint32_t line = first_line; line < last_line; ++line) {
            levels[line - first_line] = whitespace_units(line);
        }
        return levels;
    }

    if (indent_spans_revision_ != parsed_revision_) {
        indent_spans_cache_ = run_query(indent_, 0, buffer.size());
        indent_spans_revision_ = parsed_revision_;
    }
    // Keep only spans overlapping the window (including blocks that start
    // above it), so per-line work stays proportional to the window.
    std::vector<const CaptureSpan*> spans;
    spans.reserve(indent_spans_cache_.size());
    for (const CaptureSpan& span : indent_spans_cache_) {
        if (span.end > range_start && span.start < range_end) spans.push_back(&span);
    }
    std::vector<char> dedent_lines(count, 0);
    std::vector<char> zero_lines(count, 0);
    for (const CaptureSpan* span_ptr : spans) {
        const CaptureSpan& span = *span_ptr;
        if (span.name == "indent.dedent" || span.name == "indent.end" ||
            span.name == "indent.branch") {
            const uint32_t line = buffer.line_of_offset(span.start);
            if (line >= first_line && line < last_line) dedent_lines[line - first_line] = 1;
        } else if (span.name == "indent.zero") {
            const uint32_t first = buffer.line_of_offset(span.start);
            const uint32_t last =
                buffer.line_of_offset(span.end > span.start ? span.end - 1 : span.start);
            for (uint32_t line = std::max(first, first_line);
                 line <= std::min(last, last_line - 1); ++line) {
                zero_lines[line - first_line] = 1;
            }
        }
    }
    for (uint32_t line = first_line; line < last_line; ++line) {
        const uint32_t off = buffer.line_start(line);
        int level = 0;
        for (const CaptureSpan* span : spans) {
            if (span->name == "indent.begin" || span->name == "indent.align" ||
                span->name == "indent") {
                if (span->start < off && off < span->end) ++level;
            }
        }
        const size_t index = line - first_line;
        if (zero_lines[index]) {
            levels[index] = 0;
            continue;
        }
        if (dedent_lines[index]) level = std::max(0, level - 1);
        // The rendered whitespace is the floor: queries whose spans do not
        // cover a line (unknown capture styles, @indent.auto-only files,
        // shallow @indent.begin coverage) must not hide guides the text
        // visibly has. Structural depth still wins where it runs deeper
        // (blank and aligned continuation lines).
        level = std::max(level, whitespace_units(line));
        levels[index] = level;
    }
    return levels;
}

void prewarm_queries(const SyntaxProvider& provider, std::string_view lang_id) {
    GrammarHandle grammar = provider.grammar_for(lang_id);
    if (!grammar) return;
    const auto* language = static_cast<const TSLanguage*>(grammar.parser);
    for (const std::string_view kind : {"highlights", "indent", "folds", "tags"}) {
        auto source = provider.query_for(lang_id, kind);
        if (source && !source->empty()) cached_query(language, kind, *source);
    }
}

} // namespace bamboo::code_editor::logic

namespace bamboo::code_editor {

void prewarm_syntax(const SyntaxProvider& provider, std::string_view lang_id) {
    logic::prewarm_queries(provider, lang_id);
}

} // namespace bamboo::code_editor
