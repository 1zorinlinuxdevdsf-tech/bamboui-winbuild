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

#include "bracket_match_decoration.hpp"

#include <algorithm>

namespace bamboo::code_editor::logic::decorations {

namespace {

bool is_single(const std::string& s) { return s.size() == 1; }

} // namespace

void BracketMatchDecoration::on_buffer_changed(uint32_t, uint32_t) { dirty_ = true; }

void BracketMatchDecoration::prepare(uint32_t, uint32_t, const DecorationContext& ctx) {
    const uint32_t caret = ctx.selection.caret();
    if (ctx.selection.has_range()) {
        match_.reset();
        caret_seen_ = caret;
        return;
    }
    if (!dirty_ && caret_seen_ == caret) return;
    match_.reset();
    caret_seen_ = caret;
    dirty_ = false;
    const std::string& text = const_cast<EditorBuffer&>(ctx.buffer).text();

    // Candidate bracket positions: at the caret, or just before it.
    const uint32_t candidates[2] = {caret, caret > 0 ? caret - 1 : caret};
    for (uint32_t pos : candidates) {
        if (pos >= text.size()) continue;
        const char c = text[pos];
        for (const auto& pair : ctx.syntax.config().brackets) {
            if (!is_single(pair.first) || !is_single(pair.second)) continue;
            const char open = pair.first[0];
            const char close = pair.second[0];
            if (c == open) {
                int depth = 0;
                for (uint32_t i = pos; i < text.size(); ++i) {
                    if (text[i] == open) ++depth;
                    else if (text[i] == close && --depth == 0) {
                        match_ = {{pos, i}};
                        return;
                    }
                }
            } else if (c == close) {
                int depth = 0;
                for (long i = long(pos); i >= 0; --i) {
                    if (text[size_t(i)] == close) ++depth;
                    else if (text[size_t(i)] == open && --depth == 0) {
                        match_ = {{uint32_t(i), pos}};
                        return;
                    }
                }
            }
        }
    }
}

void BracketMatchDecoration::decorate_line(uint32_t line, LineDecor& out,
                                           const DecorationContext& ctx) {
    if (!match_) return;
    EditorBuffer& buffer = const_cast<EditorBuffer&>(ctx.buffer);
    const uint32_t line_start = buffer.line_start(line);
    const uint32_t line_end = buffer.line_end(line);
    const std::string text_line = buffer.line_text(line);
    const Color color{ctx.theme.primary.r, ctx.theme.primary.g, ctx.theme.primary.b, 90};
    for (uint32_t pos : {match_->first, match_->second}) {
        if (pos < line_start || pos >= line_end) continue;
        const uint32_t col = pos - line_start;
        const float x = ctx.measure ? ctx.measure(std::string_view(text_line).substr(0, col)) : 0.0f;
        const float w = ctx.measure ? ctx.measure(std::string_view(text_line).substr(col, 1)) : 0.0f;
        if (w > 0.0f) out.rects.push_back({x, w, color});
    }
}

} // namespace bamboo::code_editor::logic::decorations
