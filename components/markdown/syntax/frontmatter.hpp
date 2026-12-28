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

#include <string>
#include <utility>
#include <vector>

#include "line_model.hpp"

namespace bamboo::markdown::detail {

struct FrontmatterData {
    std::string body{}; // raw frontmatter body without delimiter lines
    std::vector<std::pair<std::string, std::string>> properties{};
    std::vector<Property> info{};
    bool toml = false;
};

// Parses the frontmatter lines [begin, end) (excluding `---`/`+++` fences).
bool parse_frontmatter(const std::vector<Line>& lines, size_t begin, size_t end,
                       FrontmatterData& out);

} // namespace bamboo::markdown::detail
