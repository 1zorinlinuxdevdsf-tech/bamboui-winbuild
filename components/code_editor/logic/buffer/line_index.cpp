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

#include "line_index.hpp"

#include <algorithm>

namespace bamboo::code_editor::logic {

void LineIndex::rebuild(std::string_view text) {
    starts_.assign(1, 0);
    for (size_t i = 0; i < text.size(); ++i) {
        if (text[i] == '\n') starts_.push_back(uint32_t(i + 1));
    }
}

uint32_t LineIndex::line_start(uint32_t line) const {
    if (line >= starts_.size()) return starts_.empty() ? 0 : starts_.back();
    return starts_[line];
}

uint32_t LineIndex::line_end(uint32_t line, uint32_t text_size) const {
    if (line + 1 < starts_.size()) {
        // Content excludes the newline itself.
        return starts_[line + 1] > 0 ? starts_[line + 1] - 1 : 0;
    }
    return text_size;
}

uint32_t LineIndex::line_of_offset(uint32_t offset) const {
    if (starts_.size() <= 1) return 0;
    const auto it = std::upper_bound(starts_.begin(), starts_.end(), offset);
    return uint32_t(it - starts_.begin()) - 1;
}

uint32_t LineIndex::column_of_offset(uint32_t offset) const {
    return offset - line_start(line_of_offset(offset));
}

uint32_t LineIndex::offset_of(uint32_t line, uint32_t column, uint32_t text_size) const {
    line = std::min(line, uint32_t(starts_.size()) - 1);
    const uint32_t start = starts_[line];
    const uint32_t end = line_end(line, text_size);
    return std::min(start + column, end);
}

} // namespace bamboo::code_editor::logic
