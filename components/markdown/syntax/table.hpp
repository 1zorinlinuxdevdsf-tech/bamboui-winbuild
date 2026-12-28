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
#include <bamboo/components/markdown/MarkdownDocument.hpp>

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace bamboo::markdown::detail {

struct TableCellSlice {
    size_t begin = 0; // byte index in the supplied line
    size_t end = 0;   // exclusive
};

struct TableRowSplit {
    std::vector<TableCellSlice> cells;
};

// Splits a GFM table row into trimmed cell slices. Understands backtick code
// spans by matching runs of the exact same length, backslash escapes (\|)
// and optional leading/trailing unescaped pipes. Offsets index into `line`.
TableRowSplit split_table_row(std::string_view line);

struct ParsedTableCell {
    std::string text{};
    SourceRange range{};
    std::vector<uint32_t> source_map{}; // byte map into source; size text+1
};

// Converts a split row into cell text (unescaping \|) with exact source
// ranges and a per-byte source map. Missing cells are not synthesised here.
std::vector<ParsedTableCell> parse_table_cells(std::string_view line, uint32_t line_offset,
                                               std::string_view source,
                                               size_t max_cells);

bool parse_table_delimiter(std::string_view line, std::vector<Align>& aligns,
                           int max_columns);

} // namespace bamboo::markdown::detail
