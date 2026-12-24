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

#include "line_index.hpp"
#include "piece_table.hpp"

#include <cstdint>
#include <string>
#include <string_view>

namespace bamboo::code_editor::logic {

// The editor document: a piece table plus its line index and a materialized
// text cache. Every edit bumps `revision` and records the dirty range in new
// coordinates, which is what syntax clients and decorations consume to
// invalidate incrementally instead of rescanning the whole document.
class EditorBuffer {
public:
    void set_text(std::string text);

    [[nodiscard]] uint32_t size() const { return pieces_.size(); }
    [[nodiscard]] bool empty() const { return pieces_.empty(); }
    [[nodiscard]] uint32_t revision() const { return revision_; }
    // Monotonic count of edits. SyntaxEngine uses it to know whether exactly
    // one edit happened since the last parse (safe incremental ts_tree_edit)
    // or several were coalesced by a fast typist/paste (full reparse needed).
    [[nodiscard]] uint32_t edit_serial() const { return edit_serial_; }
    [[nodiscard]] uint32_t dirty_start() const { return dirty_start_; }
    [[nodiscard]] uint32_t dirty_end() const { return dirty_end_; }

    // Materialized text (rebuilt lazily after an edit) and its line index.
    const std::string& text();
    [[nodiscard]] uint32_t line_count();
    [[nodiscard]] std::string line_text(uint32_t line);
    [[nodiscard]] uint32_t line_start(uint32_t line);
    [[nodiscard]] uint32_t line_end(uint32_t line);
    [[nodiscard]] uint32_t line_of_offset(uint32_t offset);
    [[nodiscard]] uint32_t column_of_offset(uint32_t offset);
    [[nodiscard]] uint32_t offset_of(uint32_t line, uint32_t column);

    // The most recent edit, in pre-edit coordinates (for ts_tree_edit).
    // `last_edit_valid` is false after set_text(): the document was replaced
    // wholesale, so an incremental client cannot apply last_edit() to its old
    // tree and must parse from scratch.
    [[nodiscard]] const EditRecord& last_edit() const { return last_edit_; }
    [[nodiscard]] bool last_edit_valid() const { return last_edit_valid_; }

    EditRecord insert(uint32_t pos, std::string_view inserted);
    EditRecord erase(uint32_t pos, uint32_t len);
    EditRecord replace(uint32_t pos, uint32_t len, std::string_view inserted);
    void apply(const EditRecord& record, bool inverse);

private:
    void touch(uint32_t pos, uint32_t removed_len, uint32_t inserted_len);
    void ensure_fresh();

    PieceTable pieces_;
    EditRecord last_edit_;
    bool last_edit_valid_ = false;
    LineIndex index_;
    std::string cache_;
    bool fresh_ = true;
    uint32_t revision_ = 0;
    uint32_t edit_serial_ = 0;
    uint32_t dirty_start_ = 0;
    uint32_t dirty_end_ = 0;
};

} // namespace bamboo::code_editor::logic
