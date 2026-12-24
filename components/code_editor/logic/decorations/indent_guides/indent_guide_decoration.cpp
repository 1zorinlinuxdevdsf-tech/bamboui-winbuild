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

#include "indent_guide_decoration.hpp"

#include <algorithm>
#include <cmath>

namespace bamboo::code_editor::logic::decorations {

void IndentGuideDecoration::on_buffer_changed(uint32_t, uint32_t) { dirty_ = true; }

namespace {

size_t gcd_size(size_t a, size_t b) {
    while (b != 0) {
        const size_t r = a % b;
        a = b;
        b = r;
    }
    return a;
}

std::string_view leading_prefix(std::string_view line) {
    size_t i = 0;
    while (i < line.size() && (line[i] == ' ' || line[i] == '\t')) ++i;
    return line.substr(0, i);
}

} // namespace

void IndentGuideDecoration::prepare(uint32_t first_line, uint32_t last_line,
                                    const DecorationContext& ctx) {
    const size_t count = last_line > first_line ? size_t(last_line - first_line) : 0;
    // The cache is keyed by everything the pixels depend on: window,
    // buffer revision, font size (zoom) and family. Omitting the window
    // shifts levels by the scroll delta; omitting size/family keeps
    // stale pixel widths after a zoom or font change until scrolling
    // happens to change the window and force a recompute.
    const uint32_t revision = ctx.buffer.revision();
    if (!dirty_ && window_first_ == first_line && cols_.size() == count &&
        cached_revision_ == revision && cached_font_size_ == ctx.font_size &&
        cached_family_ == ctx.font_family) {
        return;
    }
    window_first_ = first_line;
    cached_revision_ = revision;
    cached_font_size_ = ctx.font_size;
    cached_family_ = ctx.font_family;
    dirty_ = false;
    if (!ctx.measure) {
        cols_.assign(count, 0.0f);
        return;
    }
    EditorBuffer& buffer = const_cast<EditorBuffer&>(ctx.buffer);

    // One indent unit in editor-font pixels, inferred from the whole
    // buffer so it cannot drift with the scroll window: a tab's rendered
    // width for tab files, else (gcd of space indents) space widths.
    if (unit_revision_ != buffer.revision() || unit_font_size_ != ctx.font_size ||
        unit_family_ != ctx.font_family) {
        unit_revision_ = buffer.revision();
        unit_font_size_ = ctx.font_size;
        unit_family_ = ctx.font_family;
        const std::string& text = buffer.text();
        bool has_tab = false;
        size_t g = 0;
        const uint32_t total = buffer.line_count();
        for (uint32_t line = 0; line < total; ++line) {
            const uint32_t s = buffer.line_start(line);
            const uint32_t e = buffer.line_end(line);
            size_t i = s;
            bool all_spaces = true;
            while (i < e && (text[i] == ' ' || text[i] == '\t')) {
                if (text[i] == '\t') {
                    has_tab = true;
                    all_spaces = false;
                }
                ++i;
            }
            if (all_spaces && i > s) g = gcd_size(g, i - s);
        }
        if (has_tab) {
            unit_width_ = ctx.measure("\t");
        } else if (g > 0) {
            unit_width_ = float(g) * ctx.measure(" ");
        } else {
            unit_width_ = ctx.measure(ctx.syntax.config().indent_unit);
        }
        if (unit_width_ <= 0.0f) unit_width_ = ctx.measure("    ");
    }

    // Measured indent width per window line; blank lines inherit the
    // minimum of their non-blank neighbours (searched in the buffer, not
    // just the window) so guides run through blanks instead of cutting.
    cols_.assign(count, 0.0f);
    std::vector<char> blank(count, 0);
    std::vector<float> widths(count, 0.0f);
    for (uint32_t line = first_line; line < last_line; ++line) {
        const std::string text = buffer.line_text(line);
        const std::string_view prefix = leading_prefix(text);
        const size_t index = line - first_line;
        blank[index] = char(prefix.size() == text.size());
        widths[index] = blank[index] ? 0.0f : ctx.measure(prefix);
    }
    auto width_of = [&](uint32_t line) {
        const std::string text = buffer.line_text(line);
        const std::string_view prefix = leading_prefix(text);
        if (prefix.size() == text.size()) return -1.0f;
        return ctx.measure(prefix);
    };
    for (size_t i = 0; i < count; ++i) {
        if (!blank[i]) {
            cols_[i] = widths[i];
            continue;
        }
        float prev = 0.0f;
        for (long line = long(first_line + i) - 1; line >= 0; --line) {
            const float w = width_of(uint32_t(line));
            if (w >= 0.0f) { prev = w; break; }
        }
        float next = 0.0f;
        for (uint32_t line = first_line + uint32_t(i) + 1; line < buffer.line_count(); ++line) {
            const float w = width_of(line);
            if (w >= 0.0f) { next = w; break; }
        }
        cols_[i] = prev < next ? prev : next;
    }
}

void IndentGuideDecoration::decorate_line(uint32_t line, LineDecor& out,
                                          const DecorationContext& ctx) {
    if (line < window_first_ || line - window_first_ >= cols_.size()) return;
    const float col = cols_[line - window_first_];
    if (col <= 0.0f || unit_width_ <= 0.0f) return;
    // Theme token first (--indent-guide-color); default carries border @ 43%.
    const Color color = ctx.theme.indent_guide.visible()
                            ? ctx.theme.indent_guide
                            : Color{ctx.theme.border.r, ctx.theme.border.g,
                                    ctx.theme.border.b, 110};
    // ceil(column / unit): the innermost guide stays one unit left of the
    // text, never on its first glyph.
    const int guides = int(std::ceil(double(col) / double(unit_width_)));
    for (int g = 0; g < guides; ++g) {
        out.vlines.push_back({float(g) * unit_width_, color});
    }
}

} // namespace bamboo::code_editor::logic::decorations
