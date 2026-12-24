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

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace bamboo::code_editor::logic {

// One reversible edit: at `pos`, `removed` bytes were replaced by `inserted`.
struct EditRecord {
    uint32_t pos = 0;
    std::string removed;
    std::string inserted;
};

// Classic piece table: an immutable original buffer plus an append-only add
// buffer, addressed by a list of pieces. Edits only rewrite the piece list;
// undo is the inverse record, never a snapshot of the text.
class PieceTable {
public:
    void set_text(std::string text);

    [[nodiscard]] uint32_t size() const { return size_; }
    [[nodiscard]] bool empty() const { return size_ == 0; }

    [[nodiscard]] std::string text() const;
    [[nodiscard]] std::string substr(uint32_t pos, uint32_t len) const;
    [[nodiscard]] char byte_at(uint32_t pos) const;

    EditRecord replace(uint32_t pos, uint32_t len, std::string_view inserted);
    EditRecord insert(uint32_t pos, std::string_view text) {
        return replace(pos, 0, text);
    }
    EditRecord erase(uint32_t pos, uint32_t len) { return replace(pos, len, ""); }

    // Applies a record forward (inverse=false) or as its own inverse.
    void apply(const EditRecord& record, bool inverse);

private:
    struct Piece {
        bool from_add = false;
        uint32_t start = 0;
        uint32_t len = 0;
    };
    // Ensures a piece boundary exists at `pos`; returns the piece index.
    size_t split_at(uint32_t pos);
    void coalesce();
    [[nodiscard]] std::string_view source(bool from_add) const {
        return from_add ? std::string_view(added_) : std::string_view(original_);
    }

    std::string original_;
    std::string added_;
    std::vector<Piece> pieces_;
    uint32_t size_ = 0;
};

} // namespace bamboo::code_editor::logic
