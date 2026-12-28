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
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

// Internal line model shared by the block, table and frontmatter parsers.
// A Line keeps the raw bytes of the line suffix (tabs intact) together with
// the exact source byte offset of its first byte, its physical end offset and
// the visual column where it starts (for 4-column tab stops).
namespace bamboo::markdown::detail {

struct Line {
    std::string text{};     // raw remaining bytes; interior tabs preserved
    uint32_t offset = 0;    // exact source byte offset of text[0]
    uint32_t end = 0;       // source byte offset of the physical line end
    int column = 0;         // visual column of text[0]
};

inline bool line_blank(const Line& l) {
    for (char c : l.text) {
        if (c != ' ' && c != '\t') return false;
    }
    return true;
}

inline int line_indent(const Line& l) {
    int width = 0;
    for (char c : l.text) {
        if (c == ' ') {
            ++width;
        } else if (c == '\t') {
            const int absolute = l.column + width;
            width += 4 - (absolute % 4);
        } else {
            break;
        }
    }
    return width;
}

// Byte index in l.text of the first non-whitespace byte after at most `cols`
// visual columns. Tabs count as 1..4 columns.
inline size_t indent_byte_index(const Line& l, int cols) {
    int used = 0;
    size_t i = 0;
    while (i < l.text.size() && used < cols) {
        if (l.text[i] == ' ') {
            ++used;
            ++i;
        } else if (l.text[i] == '\t') {
            const int w = 4 - ((l.column + used) % 4);
            if (used + w > cols) break;
            used += w;
            ++i;
        } else {
            break;
        }
    }
    return i;
}

// Strips up to `cols` visual columns of leading indentation. When a tab is
// split, the leftover columns become spaces (CommonMark tab expansion) and
// the exact byte offset points after the consumed tab byte.
inline Line strip_columns(const Line& l, int cols) {
    if (cols <= 0) return l;
    int used = 0;
    size_t i = 0;
    int col = l.column;
    while (i < l.text.size() && used < cols) {
        const char c = l.text[i];
        if (c == ' ') {
            ++i;
            ++used;
            ++col;
        } else if (c == '\t') {
            const int w = 4 - (col % 4);
            if (used + w <= cols) {
                used += w;
                col += w;
                ++i;
            } else {
                // A tab straddles the requested column boundary. Consume the
                // whole source byte and keep the remaining bytes with exact
                // offsets (no synthetic spaces): derived data never has to
                // guess a byte position for expanded tab columns.
                const uint32_t new_offset = l.offset + uint32_t(i + 1);
                return Line{l.text.substr(i + 1), new_offset, l.end, col + w};
            }
        } else {
            break;
        }
    }
    return Line{l.text.substr(i), l.offset + uint32_t(i), l.end, col};
}

inline Line strip_bytes(const Line& l, size_t n) {
    n = std::min(n, l.text.size());
    int col = l.column;
    for (size_t i = 0; i < n; ++i) {
        if (l.text[i] == '\t') {
            col += 4 - (col % 4);
        } else {
            col += 1;
        }
    }
    return Line{l.text.substr(n), l.offset + uint32_t(n), l.end, col};
}

inline Line strip_one_space(const Line& l) {
    if (!l.text.empty() && l.text[0] == ' ') return strip_bytes(l, 1);
    if (!l.text.empty() && l.text[0] == '\t') {
        // One column from a tab leaves expanded spaces in the logical line.
        return strip_columns(l, 1);
    }
    return l;
}

inline std::vector<Line> split_lines(std::string_view s, uint32_t base = 0) {
    std::vector<Line> out;
    size_t i = 0;
    while (i <= s.size()) {
        size_t e = s.find('\n', i);
        if (e == std::string_view::npos) e = s.size();
        const size_t raw_end = e;
        size_t content_end = raw_end;
        if (content_end > i && s[content_end - 1] == '\r') --content_end;
        Line l;
        l.offset = base + uint32_t(i);
        l.end = base + uint32_t(content_end);
        l.column = 0;
        l.text.assign(s.substr(i, content_end - i));
        out.push_back(std::move(l));
        if (e == s.size()) break;
        i = e + 1;
    }
    return out;
}

} // namespace bamboo::markdown::detail
