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

#include "piece_table.hpp"

#include <algorithm>

namespace bamboo::code_editor::logic {

void PieceTable::set_text(std::string text) {
    original_ = std::move(text);
    added_.clear();
    pieces_.clear();
    size_ = uint32_t(original_.size());
    if (size_ > 0) pieces_.push_back({false, 0, size_});
}

std::string PieceTable::text() const {
    std::string out;
    out.reserve(size_);
    for (const Piece& piece : pieces_) {
        out.append(source(piece.from_add).substr(piece.start, piece.len));
    }
    return out;
}

std::string PieceTable::substr(uint32_t pos, uint32_t len) const {
    std::string out;
    if (pos >= size_ || len == 0) return out;
    const uint32_t end = std::min(size_, pos + len);
    out.reserve(end - pos);
    uint32_t at = 0;
    for (const Piece& piece : pieces_) {
        const uint32_t next = at + piece.len;
        if (next > pos && at < end) {
            const uint32_t from = std::max(pos, at);
            const uint32_t to = std::min(end, next);
            out.append(source(piece.from_add).substr(piece.start + (from - at), to - from));
        }
        at = next;
        if (at >= end) break;
    }
    return out;
}

char PieceTable::byte_at(uint32_t pos) const {
    if (pos >= size_) return '\0';
    uint32_t at = 0;
    for (const Piece& piece : pieces_) {
        if (pos < at + piece.len) return source(piece.from_add)[piece.start + (pos - at)];
        at += piece.len;
    }
    return '\0';
}

size_t PieceTable::split_at(uint32_t pos) {
    if (pos == 0) return 0;
    uint32_t at = 0;
    for (size_t i = 0; i < pieces_.size(); ++i) {
        const Piece& piece = pieces_[i];
        const uint32_t next = at + piece.len;
        if (pos == next) return i + 1;
        if (pos > at && pos < next) {
            const uint32_t cut = pos - at;
            Piece right{piece.from_add, piece.start + cut, piece.len - cut};
            pieces_[i].len = cut;
            pieces_.insert(pieces_.begin() + static_cast<long>(i) + 1, right);
            return i + 1;
        }
        at = next;
    }
    return pieces_.size();
}

void PieceTable::coalesce() {
    std::vector<Piece> merged;
    merged.reserve(pieces_.size());
    for (const Piece& piece : pieces_) {
        if (piece.len == 0) continue;
        if (!merged.empty() && merged.back().from_add == piece.from_add &&
            merged.back().start + merged.back().len == piece.start) {
            merged.back().len += piece.len;
        } else {
            merged.push_back(piece);
        }
    }
    pieces_.swap(merged);
}

EditRecord PieceTable::replace(uint32_t pos, uint32_t len, std::string_view inserted) {
    pos = std::min(pos, size_);
    len = std::min(len, size_ - pos);
    EditRecord record;
    record.pos = pos;
    record.removed = substr(pos, len);
    record.inserted = std::string(inserted);

    const size_t begin = split_at(pos);
    const size_t end = split_at(pos + len);
    if (!inserted.empty()) {
        const uint32_t start = uint32_t(added_.size());
        added_.append(inserted);
        pieces_.insert(pieces_.begin() + static_cast<long>(begin),
                       Piece{true, start, uint32_t(inserted.size())});
    }
    pieces_.erase(pieces_.begin() + static_cast<long>(begin + (inserted.empty() ? 0 : 1)),
                  pieces_.begin() + static_cast<long>(end + (inserted.empty() ? 0 : 1)));
    size_ = size_ - len + uint32_t(inserted.size());
    coalesce();
    return record;
}

void PieceTable::apply(const EditRecord& record, bool inverse) {
    if (!inverse) {
        replace(record.pos, uint32_t(record.removed.size()), record.inserted);
    } else {
        replace(record.pos, uint32_t(record.inserted.size()), record.removed);
    }
}

} // namespace bamboo::code_editor::logic
