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

namespace bamboo::markdown {

inline std::string_view detail_trim_left(std::string_view s) {
    while (!s.empty() && (s.front() == ' ' || s.front() == '\t')) s.remove_prefix(1);
    return s;
}

namespace detail {

// Moves every range in the tree by `delta` bytes (a tail parsed on its own).
void shift_ranges(std::vector<Block>& blocks, uint32_t delta);

// Pixel size of an image file from its header (PNG, JPEG, GIF, WebP, BMP,
// SVG width/height/viewBox), cached by path in a bounded thread-safe LRU.
bool image_size(const std::string& path, int& width, int& height);
// Reads a text file up to max_bytes (used for safe local SVG loading).
bool read_text_limited(const std::string& path, size_t max_bytes, std::string& out);
// Extracts width/height from SVG markup (viewBox fallback). Returns false when
// no intrinsic size can be determined.
bool svg_dimensions(std::string_view svg, int& width, int& height);
// File byte size (0 when unreadable).
uint64_t file_size_bytes(const std::string& path);

// Recomputes heading ids in a tail parsed separately so duplicate headings do
// not collide with the stable prefix; also assigns block stable ids.
void remap_tail_ids(std::vector<Block>& tail, const std::vector<Block>& prefix);

// Stream helpers.
bool frontmatter_open_at_start(std::string_view source);

} // namespace detail
} // namespace bamboo::markdown
