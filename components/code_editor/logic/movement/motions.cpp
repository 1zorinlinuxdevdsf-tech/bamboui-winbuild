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

#include "motions.hpp"

#include <algorithm>
#include <cctype>

namespace bamboo::code_editor::logic {

namespace {

bool is_continuation(unsigned char c) { return (c & 0xC0u) == 0x80u; }

bool is_word_char(unsigned char c) {
    return std::isalnum(c) != 0 || c == '_';
}

enum class CharClass { Space, Word, Punct };

CharClass classify(unsigned char c) {
    if (c == ' ' || c == '\t' || c == '\n' || c == '\r') return CharClass::Space;
    if (is_word_char(c)) return CharClass::Word;
    return CharClass::Punct;
}

} // namespace

uint32_t utf8_prev_offset(std::string_view text, uint32_t pos) {
    if (pos == 0) return 0;
    uint32_t target = std::min(pos, uint32_t(text.size()));
    --target;
    while (target > 0 && is_continuation(static_cast<unsigned char>(text[target]))) {
        --target;
    }
    return target;
}

uint32_t utf8_next_offset(std::string_view text, uint32_t pos) {
    if (pos >= text.size()) return uint32_t(text.size());
    uint32_t target = pos + 1;
    while (target < text.size() &&
           is_continuation(static_cast<unsigned char>(text[target]))) {
        ++target;
    }
    return target;
}

uint32_t word_left_offset(std::string_view text, uint32_t pos) {
    pos = std::min(pos, uint32_t(text.size()));
    if (pos == 0) return 0;
    uint32_t at = utf8_prev_offset(text, pos);
    // Skip whitespace (including newlines), then the word/punct run.
    while (at > 0 && classify(static_cast<unsigned char>(text[at])) == CharClass::Space) {
        at = utf8_prev_offset(text, at);
    }
    if (at == 0) return 0;
    const CharClass kind = classify(static_cast<unsigned char>(text[at]));
    while (at > 0) {
        const uint32_t prev = utf8_prev_offset(text, at);
        if (classify(static_cast<unsigned char>(text[prev])) != kind) break;
        at = prev;
    }
    return at;
}

uint32_t word_right_offset(std::string_view text, uint32_t pos) {
    const uint32_t size = uint32_t(text.size());
    pos = std::min(pos, size);
    if (pos >= size) return size;
    uint32_t at = pos;
    while (at < size && classify(static_cast<unsigned char>(text[at])) == CharClass::Space) {
        at = utf8_next_offset(text, at);
    }
    if (at >= size) return size;
    const CharClass kind = classify(static_cast<unsigned char>(text[at]));
    while (at < size && classify(static_cast<unsigned char>(text[at])) == kind) {
        at = utf8_next_offset(text, at);
    }
    return at;
}

void apply_motion(EditorBuffer& buffer, Selection& selection, MotionState& motion,
                  Motion kind, bool extend, uint32_t page_lines) {
    const uint32_t caret = selection.focus;
    const uint32_t anchor_before = selection.anchor;
    uint32_t target = caret;
    const bool vertical = kind == Motion::Up || kind == Motion::Down ||
                          kind == Motion::PageUp || kind == Motion::PageDown;

    switch (kind) {
        case Motion::Left: {
            if (!extend && selection.has_range()) {
                target = selection.start();
            } else {
                target = utf8_prev_offset(buffer.text(), caret);
            }
            break;
        }
        case Motion::Right: {
            if (!extend && selection.has_range()) {
                target = selection.end();
            } else {
                target = utf8_next_offset(buffer.text(), caret);
            }
            break;
        }
        case Motion::WordLeft:
            target = word_left_offset(buffer.text(), caret);
            break;
        case Motion::WordRight:
            target = word_right_offset(buffer.text(), caret);
            break;
        case Motion::LineStart: {
            const uint32_t line = buffer.line_of_offset(caret);
            target = buffer.line_start(line);
            break;
        }
        case Motion::LineEnd: {
            const uint32_t line = buffer.line_of_offset(caret);
            target = buffer.line_end(line);
            break;
        }
        case Motion::Up:
        case Motion::Down:
        case Motion::PageUp:
        case Motion::PageDown: {
            const uint32_t line = buffer.line_of_offset(caret);
            const uint32_t column = buffer.column_of_offset(caret);
            if (!motion.goal_valid) {
                motion.goal_column = column;
                motion.goal_valid = true;
            }
            const uint32_t lines = kind == Motion::Up || kind == Motion::Down
                                       ? 1
                                       : std::max(1u, page_lines);
            const uint32_t total = buffer.line_count();
            uint32_t target_line = line;
            if (kind == Motion::Up || kind == Motion::PageUp) {
                target_line = line > lines ? line - lines : 0;
            } else {
                target_line = std::min(total - 1, line + lines);
            }
            target = buffer.offset_of(target_line, motion.goal_column);
            break;
        }
    }

    if (!vertical) motion.goal_valid = false;
    if (extend) {
        selection.anchor = anchor_before;
        selection.focus = target;
    } else {
        selection.collapse(target);
    }
}

} // namespace bamboo::code_editor::logic
