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

#include <bamboo/components/code_editor/CodeEditorTypes.hpp>

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace bamboo::code_editor::logic::diff {

// One display row of a hunk in split mode. Context lines carry their own hunk
// line index on both sides; single-sided lines carry one index; Pair carries
// the removed and added line indices paired for intra-line comparison.
struct SplitHunkRow {
    enum class Kind : uint8_t { Context, Removed, Added, Pair };
    Kind kind = Kind::Context;
    uint32_t old_index = UINT32_MAX;
    uint32_t new_index = UINT32_MAX;
};

std::vector<std::string> split_lines(std::string_view text);
std::vector<SplitHunkRow> split_hunk(const CodeDiffHunk& hunk);

// Recomputes paired removed/added lines, intra-line change ranges and totals.
void prepare_file(CodeDiffFile& file);

CodeDiffFile build_file_from_texts(const std::string& path, std::string_view before,
                                   std::string_view after, uint32_t context_lines);

std::vector<CodeDiffFile> parse_patch(std::string_view patch);

} // namespace bamboo::code_editor::logic::diff
