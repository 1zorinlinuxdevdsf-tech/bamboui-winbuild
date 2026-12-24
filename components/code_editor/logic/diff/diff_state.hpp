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

#include <bamboo/components/code_editor/CodeEditorTypes.hpp>
#include <bamboo/components/code_editor/SyntaxProvider.hpp>

#include "../buffer/buffer.hpp"
#include "../syntax_client/syntax_engine.hpp"
#include "diff_engine.hpp"

#include <cstdint>
#include <deque>
#include <string>
#include <utility>
#include <vector>

namespace bamboo::code_editor::logic {

// Presentation state for one code_editor instance in diff mode: the parsed
// files, line layout, folded context ranges, selection and syntax highlighters.
struct DiffState {
    enum class RowKind : uint8_t { FileHeader, Note, Gap, Context, Line, Pair };
    enum class Expand : uint8_t { Up, Down, All };

    struct Row {
        RowKind kind = RowKind::FileHeader;
        uint32_t file = 0;
        uint32_t hunk = 0;
        uint32_t gap = 0;
        uint32_t line = 0;       // Line: hunk line index
        uint32_t old_line = 0;   // Context: old source line; Pair: old hunk line index
        uint32_t new_line = 0;   // Context: new source line; Pair: new hunk line index
        float height = 0.0f;
    };

    struct Gap {
        uint32_t old_start = 1;
        uint32_t new_start = 1;
        uint32_t len = 0;
        bool has_len = false;
    };

    struct Reveal {
        uint32_t top = 0;
        uint32_t bottom = 0;
    };

    struct SideSyntax {
        EditorBuffer buffer;
        SyntaxEngine engine;
        std::vector<SyntaxEngine::CaptureSpan> captures;
        std::vector<SyntaxEngine::CaptureSpan> multiline;
        bool ready = false;
    };

    struct FileState {
        CodeDiffFile file;
        std::vector<std::string> old_lines;
        std::vector<std::string> new_lines;
        bool has_old_source = false;
        bool has_new_source = false;
        std::vector<Gap> gaps;
        std::vector<Reveal> revealed;
        uint32_t digits = 3;
        uint32_t additions = 0;
        uint32_t deletions = 0;
        uint32_t max_columns = 0;
        SideSyntax old_syntax;
        SideSyntax new_syntax;
        const SyntaxProvider* syntax_provider = nullptr;
        std::string syntax_lang;
        bool syntax_configured = false;
    };

    struct Cell {
        bool present = false;
        DiffLineKind kind = DiffLineKind::Context;
        uint32_t number = 0;
        const std::string* text = nullptr;
        const std::vector<std::pair<uint32_t, uint32_t>>* changes = nullptr;
        bool no_newline = false;
        uint32_t source_line = 0;
    };

    CodeDiff document;
    DiffViewMode mode = DiffViewMode::Unified;
    std::deque<FileState> files;
    std::vector<Row> rows;
    std::vector<float> row_tops;
    float line_height = 20.0f;
    float header_height = 44.0f;
    float gap_height = 32.0f;
    float note_height = 40.0f;
    float viewport_w = 0.0f;
    float viewport_h = 0.0f;
    int selected_row = -1;
    int selected_side = 1;
    bool dirty_rows = true;

    void set_document(CodeDiff doc);
    void set_mode(DiffViewMode next);
    void prepare(const SyntaxProvider* provider, const std::string& lang, float line_h);
    void rebuild_rows();

    [[nodiscard]] bool expandable(uint32_t file_index) const;
    [[nodiscard]] bool hidden(uint32_t file_index, uint32_t gap_index,
                              uint32_t* out) const;
    void expand(uint32_t file_index, uint32_t gap_index, Expand how);
    void expand_ends(uint32_t file_index, uint32_t gap_index);

    void select_row(int row_index, int side);
    void clear_selection();
    [[nodiscard]] std::string selected_text() const;
    [[nodiscard]] Cell cell(uint32_t row_index, int side) const;
    [[nodiscard]] int sole_side(uint32_t file_index) const; // -1 none, 0 old, 1 new
};

} // namespace bamboo::code_editor::logic
