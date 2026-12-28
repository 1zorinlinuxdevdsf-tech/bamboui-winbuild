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

#include "table.hpp"

#include <algorithm>

namespace bamboo::markdown::detail {

namespace {

bool is_trim_space(char c) { return c == ' ' || c == '\t' || c == '\r'; }

TableCellSlice trim_slice(std::string_view line, size_t begin, size_t end) {
    while (begin < end && is_trim_space(line[begin])) ++begin;
    while (end > begin && is_trim_space(line[end - 1])) --end;
    return {begin, end};
}

size_t find_code_span_close(std::string_view line, size_t from, size_t end, size_t ticks) {
    size_t j = from;
    while (j < end) {
        if (line[j] == '\\') {
            j += 2;
            continue;
        }
        if (line[j] != '`') {
            ++j;
            continue;
        }
        size_t run = 0;
        while (j + run < end && line[j + run] == '`') ++run;
        if (run == ticks) return j;
        j += run;
    }
    return std::string_view::npos;
}

bool escaped_at(std::string_view line, size_t i, size_t begin) {
    size_t slashes = 0;
    while (i > begin && line[i - 1] == '\\') {
        ++slashes;
        --i;
    }
    return (slashes % 2) == 1;
}

} // namespace

TableRowSplit split_table_row(std::string_view line) {
    TableRowSplit out;
    size_t begin = 0;
    size_t end = line.size();
    while (begin < end && is_trim_space(line[begin])) ++begin;
    while (end > begin && is_trim_space(line[end - 1])) --end;
    if (begin < end && line[begin] == '|') ++begin;
    if (end > begin && line[end - 1] == '|' && !escaped_at(line, end - 1, begin)) --end;

    size_t cell_begin = begin;
    size_t i = begin;
    while (i < end) {
        const char c = line[i];
        if (c == '\\') {
            i += (i + 1 < end) ? 2 : 1;
            continue;
        }
        if (c == '`') {
            size_t run = 0;
            while (i + run < end && line[i + run] == '`') ++run;
            const size_t close = find_code_span_close(line, i + run, end, run);
            if (close != std::string_view::npos) {
                i = close + run;
                continue;
            }
            i += run;
            continue;
        }
        if (c == '|') {
            out.cells.push_back(trim_slice(line, cell_begin, i));
            cell_begin = i + 1;
        }
        ++i;
    }
    out.cells.push_back(trim_slice(line, cell_begin, end));
    return out;
}

std::vector<ParsedTableCell> parse_table_cells(std::string_view line, uint32_t line_offset,
                                               std::string_view source,
                                               size_t max_cells) {
    const TableRowSplit split = split_table_row(line);
    std::vector<ParsedTableCell> out;
    out.reserve(std::min(split.cells.size(), max_cells));
    for (const TableCellSlice& slice : split.cells) {
        if (out.size() >= max_cells) break;
        ParsedTableCell cell;
        const size_t raw_begin = slice.begin;
        const size_t raw_end = slice.end;
        cell.range.begin = line_offset + uint32_t(raw_begin);
        cell.range.end = line_offset + uint32_t(raw_end);
        cell.text.reserve(raw_end - raw_begin);
        cell.source_map.reserve(raw_end - raw_begin + 1);
        size_t i = raw_begin;
        while (i < raw_end) {
            if (line[i] == '\\' && i + 1 < raw_end && line[i + 1] == '|') {
                // Escaped pipe becomes a literal pipe in cell content. Map the
                // output byte to the backslash source offset so ranges cover
                // both source bytes.
                cell.source_map.push_back(line_offset + uint32_t(i));
                cell.text.push_back('|');
                i += 2;
                continue;
            }
            // Copy one UTF-8 byte as-is; byte maps are byte exact.
            cell.source_map.push_back(line_offset + uint32_t(i));
            cell.text.push_back(line[i]);
            ++i;
        }
        cell.source_map.push_back(line_offset + uint32_t(raw_end));
        // Keep line/source arguments for future validation and API stability.
        (void)source;
        out.push_back(std::move(cell));
    }
    return out;
}

bool parse_table_delimiter(std::string_view line, std::vector<Align>& aligns,
                           int max_columns) {
    if (line.find('-') == std::string_view::npos) return false;
    if (line.find('|') == std::string_view::npos && line.find(':') == std::string_view::npos) {
        return false;
    }
    aligns.clear();
    const TableRowSplit split = split_table_row(line);
    if (split.cells.empty() || int(split.cells.size()) > std::max(1, max_columns)) return false;
    for (const TableCellSlice& slice : split.cells) {
        if (slice.end <= slice.begin) return false;
        const std::string_view cell = line.substr(slice.begin, slice.end - slice.begin);
        const bool left = !cell.empty() && cell.front() == ':';
        const bool right = !cell.empty() && cell.back() == ':';
        std::string_view dashes = cell;
        if (left) dashes.remove_prefix(1);
        if (right && !dashes.empty()) dashes.remove_suffix(1);
        if (dashes.empty()) return false;
        for (char ch : dashes) {
            if (ch != '-') return false;
        }
        aligns.push_back(left && right ? Align::Center
                                       : right ? Align::Right
                                               : left ? Align::Left : Align::None);
    }
    return !aligns.empty();
}

} // namespace bamboo::markdown::detail
