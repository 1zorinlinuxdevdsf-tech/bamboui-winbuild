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

#include "buffer.hpp"

#include <algorithm>

namespace bamboo::code_editor::logic {

void EditorBuffer::set_text(std::string text) {
    pieces_.set_text(std::move(text));
    fresh_ = false;
    last_edit_valid_ = false;
    ++revision_;
    ++edit_serial_;
    dirty_start_ = 0;
    dirty_end_ = pieces_.size();
}

void EditorBuffer::ensure_fresh() {
    if (fresh_) return;
    cache_ = pieces_.text();
    index_.rebuild(cache_);
    fresh_ = true;
}

const std::string& EditorBuffer::text() {
    ensure_fresh();
    return cache_;
}

uint32_t EditorBuffer::line_count() {
    ensure_fresh();
    return index_.line_count();
}

std::string EditorBuffer::line_text(uint32_t line) {
    ensure_fresh();
    const uint32_t start = index_.line_start(line);
    const uint32_t end = index_.line_end(line, pieces_.size());
    return cache_.substr(start, end - start);
}

uint32_t EditorBuffer::line_start(uint32_t line) {
    ensure_fresh();
    return index_.line_start(line);
}

uint32_t EditorBuffer::line_end(uint32_t line) {
    ensure_fresh();
    return index_.line_end(line, pieces_.size());
}

uint32_t EditorBuffer::line_of_offset(uint32_t offset) {
    ensure_fresh();
    return index_.line_of_offset(std::min(offset, pieces_.size()));
}

uint32_t EditorBuffer::column_of_offset(uint32_t offset) {
    ensure_fresh();
    return index_.column_of_offset(std::min(offset, pieces_.size()));
}

uint32_t EditorBuffer::offset_of(uint32_t line, uint32_t column) {
    ensure_fresh();
    return index_.offset_of(line, column, pieces_.size());
}

void EditorBuffer::touch(uint32_t pos, uint32_t removed_len, uint32_t inserted_len) {
    fresh_ = false;
    ++revision_;
    ++edit_serial_;
    dirty_start_ = pos;
    dirty_end_ = pos + inserted_len;
    (void)removed_len;
}

EditRecord EditorBuffer::insert(uint32_t pos, std::string_view inserted) {
    EditRecord record = pieces_.insert(pos, inserted);
    last_edit_ = record;
    last_edit_valid_ = true;
    touch(record.pos, 0, uint32_t(inserted.size()));
    return record;
}

EditRecord EditorBuffer::erase(uint32_t pos, uint32_t len) {
    EditRecord record = pieces_.erase(pos, len);
    last_edit_ = record;
    last_edit_valid_ = true;
    touch(record.pos, len, 0);
    return record;
}

EditRecord EditorBuffer::replace(uint32_t pos, uint32_t len, std::string_view inserted) {
    EditRecord record = pieces_.replace(pos, len, inserted);
    last_edit_ = record;
    last_edit_valid_ = true;
    touch(record.pos, len, uint32_t(inserted.size()));
    return record;
}

void EditorBuffer::apply(const EditRecord& record, bool inverse) {
    pieces_.apply(record, inverse);
    last_edit_ = inverse ? EditRecord{record.pos, record.inserted, record.removed} : record;
    last_edit_valid_ = true;
    if (!inverse) {
        touch(record.pos, uint32_t(record.removed.size()), uint32_t(record.inserted.size()));
    } else {
        touch(record.pos, uint32_t(record.inserted.size()), uint32_t(record.removed.size()));
    }
}

} // namespace bamboo::code_editor::logic
