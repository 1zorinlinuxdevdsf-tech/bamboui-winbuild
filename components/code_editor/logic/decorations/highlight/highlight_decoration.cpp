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

#include "highlight_decoration.hpp"

#include "../../syntax_style.hpp"

#include <algorithm>
#include <string_view>

namespace bamboo::code_editor::logic::decorations {

void HighlightDecoration::on_buffer_changed(uint32_t, uint32_t) { dirty_ = true; }

void HighlightDecoration::prepare(uint32_t first_line, uint32_t last_line,
                                  const DecorationContext& ctx) {
    if (!dirty_ && first_line == window_first_ && last_line == window_last_) return;
    window_first_ = first_line;
    window_last_ = last_line;
    dirty_ = false;
    spans_.clear();
    by_line_.clear();
    wide_.clear();
    if (first_line >= last_line) return;
    // Buffer is logically const here; line offsets go through the context's
    // mutable buffer reference via the syntax engine's range inputs only.
    EditorBuffer& buffer = const_cast<EditorBuffer&>(ctx.buffer);
    const uint32_t start = buffer.line_start(first_line);
    const uint32_t end = buffer.line_end(last_line - 1);
    spans_ = ctx.syntax.highlights_in(start, end);
    for (const auto& span : spans_) {
        if (span.end <= span.start) continue;
        const uint32_t l0 = buffer.line_of_offset(span.start);
        const uint32_t l1 = buffer.line_of_offset(span.end - 1);
        if (l1 < first_line || l0 >= last_line) continue;
        const uint32_t a = std::max(l0, first_line);
        const uint32_t b = std::min(l1, last_line - 1);
        if (b - a > 64) {
            wide_.push_back(&span);
            continue;
        }
        for (uint32_t line = a; line <= b; ++line) by_line_[line].push_back(&span);
    }
}

void HighlightDecoration::decorate_line(uint32_t line, LineDecor& out,
                                        const DecorationContext& ctx) {
    // EditorBuffer line queries are non-const (lazy index); the context
    // already hands us the live buffer, so this cast is just const plumbing.
    EditorBuffer& buffer = const_cast<EditorBuffer&>(ctx.buffer);
    const std::string text = buffer.line_text(line);
    if (text.empty() || spans_.empty()) return;
    const uint32_t line_start = buffer.line_start(line);

    const auto bucket = by_line_.find(line);
    const std::vector<const SyntaxEngine::CaptureSpan*>& mine =
        bucket != by_line_.end() ? bucket->second : wide_;
    // Segment boundaries: line edges plus every span edge inside the line.
    // (mine holds this line's bucket; wide spans are appended per run below.)
    std::vector<uint32_t> cuts{0, uint32_t(text.size())};
    for (const SyntaxEngine::CaptureSpan* span : mine) {
        if (span->end <= line_start || span->start >= line_start + text.size()) continue;
        cuts.push_back(std::max(span->start, line_start) - line_start);
        cuts.push_back(std::min(span->end, line_start + uint32_t(text.size())) - line_start);
    }
    for (const SyntaxEngine::CaptureSpan* span : wide_) {
        if (span->end <= line_start || span->start >= line_start + text.size()) continue;
        cuts.push_back(std::max(span->start, line_start) - line_start);
        cuts.push_back(std::min(span->end, line_start + uint32_t(text.size())) - line_start);
    }
    std::sort(cuts.begin(), cuts.end());
    cuts.erase(std::unique(cuts.begin(), cuts.end()), cuts.end());

    for (size_t i = 0; i + 1 < cuts.size(); ++i) {
        const uint32_t a = line_start + cuts[i];
        const uint32_t b = line_start + cuts[i + 1];
        // Winning capture: the most specific (shortest) covering span.
        const SyntaxEngine::CaptureSpan* best = nullptr;
        auto consider = [&](const SyntaxEngine::CaptureSpan* span) {
            if (span->start <= a && b <= span->end &&
                (!best || (span->end - span->start) <= (best->end - best->start))) {
                best = span;
            }
        };
        for (const SyntaxEngine::CaptureSpan* span : mine) consider(span);
        for (const SyntaxEngine::CaptureSpan* span : wide_) consider(span);
        TextRun run;
        run.text = text.substr(cuts[i], cuts[i + 1] - cuts[i]);
        if (best) {
            const SyntaxTokenStyle style = syntax_style_for(best->name, ctx.theme);
            run.color = style.color;
            run.weight = style.weight;
            run.italic = style.italic;
        } else {
            run.color = ctx.theme.fg;
        }
        if (!out.runs.empty() && out.runs.back().color.r == run.color.r &&
            out.runs.back().color.g == run.color.g &&
            out.runs.back().color.b == run.color.b &&
            out.runs.back().weight == run.weight && out.runs.back().italic == run.italic) {
            out.runs.back().text += run.text;
        } else {
            out.runs.push_back(std::move(run));
        }
    }
}

} // namespace bamboo::code_editor::logic::decorations
