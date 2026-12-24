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

#include "underline_decoration.hpp"

#include <algorithm>
#include <string_view>

namespace bamboo::code_editor::logic::decorations {

void UnderlineDecoration::decorate_line(uint32_t line, LineDecor& out,
                                        const DecorationContext& ctx) {
    if (!spans_ || spans_->empty()) return;
    EditorBuffer& buffer = const_cast<EditorBuffer&>(ctx.buffer);
    const uint32_t line_start = buffer.line_start(line);
    const uint32_t line_end = buffer.line_end(line);
    const std::string& text = buffer.text();
    const std::string_view line_text =
        line_end > line_start
            ? std::string_view(text.data() + line_start, line_end - line_start)
            : std::string_view{};
    const uint32_t line_len = uint32_t(line_text.size());
    const float min_width = ctx.measure ? std::max(4.0f, ctx.measure(" ")) : 4.0f;
    // A minified file can be one megabyte-long line. Shaping the whole prefix
    // every frame is wasted work for a stroke the viewport clips; cap the
    // measured run (this is far past any realistic visible horizontal scroll).
    constexpr uint32_t kMaxMeasuredBytes = 16384;

    for (const EditorUnderline& span : *spans_) {
        if (line < span.start_line || line > span.end_line) continue;
        uint32_t start_col = line == span.start_line ? span.start_column : 0;
        uint32_t end_col = line == span.end_line ? span.end_column : line_len;
        start_col = std::min(start_col, line_len);
        end_col = std::min(end_col, line_len);
        if (end_col < start_col) std::swap(start_col, end_col);
        end_col = std::min(end_col, start_col + kMaxMeasuredBytes);
        if (start_col == end_col) end_col = std::min(line_len, start_col + 1);

        // x needs the prefix; the width only needs the span itself (measured
        // once, not as two nearly-identical long prefixes).
        const float x0 = (start_col == 0 || !ctx.measure)
                             ? 0.0f
                             : ctx.measure(line_text.substr(0, start_col));
        float width = min_width;
        if (end_col > start_col && ctx.measure) {
            width = std::max(width, ctx.measure(
                                        line_text.substr(start_col, end_col - start_col)));
        }
        out.underlines.push_back({x0, width, span.color, span.style});
    }
}

} // namespace bamboo::code_editor::logic::decorations
