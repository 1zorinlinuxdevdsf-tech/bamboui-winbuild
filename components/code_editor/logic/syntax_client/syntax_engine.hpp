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

#include "../buffer/buffer.hpp"

#include <bamboo/components/code_editor/CodeEditorTypes.hpp>

#include <bamboo/components/code_editor/SyntaxProvider.hpp>

#include <tree_sitter/api.h>

#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace bamboo::code_editor::logic {

// Incremental tree-sitter client behind the editor's SyntaxProvider. The
// host owns grammars and .scm sources; this class owns the parser, the tree,
// compiled queries and the edit-to-edit incremental reparse.
class SyntaxEngine {
public:
    SyntaxEngine() = default;
    ~SyntaxEngine();
    SyntaxEngine(const SyntaxEngine&) = delete;
    SyntaxEngine& operator=(const SyntaxEngine&) = delete;

    // (Re)attaches a provider/language. Drops the tree and compiled queries.
    void set_provider(const SyntaxProvider* provider, std::string lang_id);
    [[nodiscard]] const SyntaxProvider* provider() const { return provider_; }
    [[nodiscard]] const std::string& language_id() const { return lang_id_; }
    [[nodiscard]] const LangConfig& config() const { return config_; }
    [[nodiscard]] bool has_parser() const { return parser_ != nullptr && language_ != nullptr; }
    [[nodiscard]] bool has_highlights() const { return highlights_ != nullptr; }
    [[nodiscard]] bool has_indent() const { return indent_ != nullptr; }
    [[nodiscard]] bool has_folds() const { return folds_ != nullptr; }
    [[nodiscard]] bool has_tags() const { return tags_ != nullptr; }
    [[nodiscard]] uint32_t parsed_revision() const { return parsed_revision_; }

    // ERROR / MISSING nodes from the last parse. Refreshed by
    // on_buffer_changed; empty when the language has no parser.
    [[nodiscard]] const std::vector<SyntaxIssue>& issues() const { return issues_; }

    // Reparses when the buffer revision moved (incremental via ts_tree_edit
    // when the last edit is known). Safe to call on every build.
    void on_buffer_changed(EditorBuffer& buffer);

    struct CaptureSpan {
        uint32_t start = 0;
        uint32_t end = 0;
        std::string name;
    };

    struct DocumentSymbolInfo {
        std::string kind; // "class", "function", ... (tags.scm suffix or node type)
        std::string name;
        uint32_t start_offset = 0;
        uint32_t end_offset = 0;
        uint32_t start_line = 0;
        uint32_t end_line = 0;
    };

    // Flat document symbols (tags.scm definitions when available, else a
    // generic name-field tree walk). Cached per parsed revision.
    [[nodiscard]] std::vector<DocumentSymbolInfo> document_symbols(EditorBuffer& buffer) const;

    // Highlight captures overlapping [start, end), in query order.
    [[nodiscard]] std::vector<CaptureSpan> highlights_in(uint32_t start, uint32_t end) const;
    // @fold node ranges (byte offsets) overlapping [start, end).
    [[nodiscard]] std::vector<std::pair<uint32_t, uint32_t>> folds_in(uint32_t start,
                                                                      uint32_t end) const;
    // Indent level per line in [first_line, last_line], from indent.scm when
    // present, else from leading whitespace measured in indent units.
    [[nodiscard]] std::vector<int> indent_levels(uint32_t first_line, uint32_t last_line,
                                                 EditorBuffer& buffer) const;
    // Byte offsets inside a leading-whitespace prefix where each indent
    // unit ends: a tab is one unit; spaces are chunked by the unit length
    // (the config unit when it is all spaces, else 4). Shared by level
    // counting and guide placement so both follow the rendered line.
    static std::vector<uint32_t> indent_unit_boundaries(std::string_view prefix,
                                                        std::string_view unit);
    static int whitespace_indent_units(std::string_view prefix, std::string_view unit);

private:
    [[nodiscard]] std::vector<CaptureSpan> run_query(TSQuery* query, uint32_t start,
                                                      uint32_t end) const;
    TSQuery* compile_query(std::string_view kind);
    void reset_parser();

    const SyntaxProvider* provider_ = nullptr;
    std::string lang_id_;
    LangConfig config_;
    TSParser* parser_ = nullptr;
    TSTree* tree_ = nullptr;
    const TSLanguage* language_ = nullptr;
    TSQuery* highlights_ = nullptr;
    TSQuery* indent_ = nullptr;
    TSQuery* folds_ = nullptr;
    TSQuery* tags_ = nullptr;
    mutable std::vector<DocumentSymbolInfo> symbols_cache_;
    std::vector<SyntaxIssue> issues_{};
    // Full-document indent spans, cached per parsed revision. A windowed
    // query drops blocks that start above the window, so levels (and thus
    // guides) would change with the scroll position.
    mutable std::vector<CaptureSpan> indent_spans_cache_;
    mutable uint32_t indent_spans_revision_ = UINT32_MAX;
    mutable uint32_t symbols_revision_ = UINT32_MAX;
    uint32_t parsed_revision_ = UINT32_MAX;
    uint32_t parsed_serial_ = UINT32_MAX;
};

} // namespace bamboo::code_editor::logic
