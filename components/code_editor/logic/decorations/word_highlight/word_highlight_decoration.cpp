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

#include "word_highlight_decoration.hpp"

#include <algorithm>
#include <cctype>

namespace bamboo::code_editor::logic::decorations {

namespace {

bool is_word_char(char c) {
    return std::isalnum(static_cast<unsigned char>(c)) != 0 || c == '_';
}

} // namespace

void WordHighlightDecoration::on_buffer_changed(uint32_t, uint32_t) { dirty_ = true; }

void WordHighlightDecoration::prepare(uint32_t first_line, uint32_t last_line,
                                      const DecorationContext& ctx) {
    if (ctx.selection.has_range()) {
        hits_.clear();
        word_.clear();
        return;
    }
    EditorBuffer& buffer = const_cast<EditorBuffer&>(ctx.buffer);
    const std::string& text = buffer.text();
    uint32_t caret = ctx.selection.caret();
    if (caret >= text.size() || !is_word_char(text[caret])) {
        if (caret == 0 || !is_word_char(text[caret - 1])) {
            // No word under the caret: nothing to highlight.
            if (!dirty_ && word_.empty() && first_line == win_first_ &&
                last_line == win_last_) {
                return;
            }
            hits_.clear();
            word_.clear();
            win_first_ = first_line;
            win_last_ = last_line;
            dirty_ = false;
            return;
        }
        --caret;
    }
    uint32_t begin = caret;
    while (begin > 0 && is_word_char(text[begin - 1])) --begin;
    uint32_t end = caret + 1;
    while (end < text.size() && is_word_char(text[end])) ++end;
    const std::string word = end > begin ? text.substr(begin, end - begin) : std::string();
    // Recompute only when the buffer, the word, or the window changed;
    // caret moves inside the same word keep the cached hits.
    if (!dirty_ && word == word_ && first_line == win_first_ &&
        last_line == win_last_) {
        return;
    }
    hits_.clear();
    word_ = word;
    win_first_ = first_line;
    win_last_ = last_line;
    dirty_ = false;
    if (word.size() < 2 || last_line <= first_line) return;

    const uint32_t range_start = buffer.line_start(first_line);
    const uint32_t range_end = buffer.line_end(last_line - 1);
    size_t at = range_start;
    while (true) {
        const size_t found = text.find(word, at);
        if (found == std::string::npos || found + word.size() > range_end) break;
        const bool left_ok = found == 0 || !is_word_char(text[found - 1]);
        const bool right_ok = !is_word_char(text[found + word.size()]);
        if (left_ok && right_ok) {
            hits_.push_back({uint32_t(found), uint32_t(found + word.size())});
        }
        at = found + 1;
    }
}

void WordHighlightDecoration::decorate_line(uint32_t line, LineDecor& out,
                                            const DecorationContext& ctx) {
    if (hits_.empty()) return;
    EditorBuffer& buffer = const_cast<EditorBuffer&>(ctx.buffer);
    const uint32_t line_start = buffer.line_start(line);
    const uint32_t line_end = buffer.line_end(line);
    const std::string text_line = buffer.line_text(line);
    const Color color{ctx.theme.primary.r, ctx.theme.primary.g, ctx.theme.primary.b, 45};
    for (const auto& hit : hits_) {
        if (hit.second <= line_start || hit.first >= line_end) continue;
        const uint32_t col = std::max(hit.first, line_start) - line_start;
        const uint32_t len = std::min(hit.second, line_end) - std::max(hit.first, line_start);
        const float x = ctx.measure ? ctx.measure(std::string_view(text_line).substr(0, col)) : 0.0f;
        const float w = ctx.measure ? ctx.measure(std::string_view(text_line).substr(col, len)) : 0.0f;
        if (w > 0.0f) out.rects.push_back({x, w, color});
    }
}

} // namespace bamboo::code_editor::logic::decorations
