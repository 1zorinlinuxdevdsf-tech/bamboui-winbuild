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

#include "minimap_palette.hpp"

#include "../syntax_client/syntax_engine.hpp"

#include <bamboo/components/code_editor/CodeEditorTypes.hpp>
#include <bamboo/ui/color.hpp>
#include <bamboo/ui/theme.hpp>

#include <cstddef>
#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

namespace bamboo::code_editor::logic {
class EditorBuffer;
} // namespace bamboo::code_editor::logic

namespace bamboo::code_editor::logic::minimap {

// One solid colored cluster on a minimap row (already converted to minimap
// content pixels). Whitespace is dropped; tokens of the same color merge.
struct MinimapSegment {
    float x = 0.0f;
    float w = 0.0f;
    Color color{};
};

struct MinimapLine {
    std::vector<MinimapSegment> segments;
};

struct MinimapCacheStats {
    uint64_t generation = 0;
    uint64_t lines_built = 0;
    uint64_t cache_hits = 0;
    // Number of syntax span window preparations / actual syntax queries for
    // this content key. Used by tests/benchmarks to verify lazy scrolling
    // reuses the prefetched window instead of re-querying per frame.
    uint64_t window_prepares = 0;
    uint64_t syntax_queries = 0;
    size_t cached_lines = 0;
};

// Compact per-line cache for the minimap. It never shapes text or asks the
// font system for metrics: each visible line becomes a few colored rectangles
// derived from buffer text + cached syntax capture spans. Entries are only
// built for the visible minimap window, retained across scroll frames, and
// dropped when the buffer/syntax/theme/size key changes (mirroring Zed's
// linked minimap editor, which repaints only its visible rows).
class MinimapCache {
public:
    void reset();

    // Ensures lines in [first_line, last_line) exist for the current key and
    // returns compact line data through line(). `content_width` is the inner
    // minimap width in logical px (lane width minus padding).
    void sync(EditorBuffer& buffer, const SyntaxEngine& syntax, const Theme& theme,
              const MinimapOptions& options, float content_width,
              uint32_t first_line, uint32_t last_line);

    // Lazy-window variant: builds only [build_first, build_last) while
    // keeping syntax capture spans for a wider prefetched query window
    // around it (Innerta-style viewport neighborhood). Lines already built
    // are retained across calls until the content key changes, so moving the
    // visible minimap window only pays for the newly revealed lines instead
    // of re-querying/re-shaping the document or rebuilding the tree.
    void ensure(EditorBuffer& buffer, const SyntaxEngine& syntax, const Theme& theme,
                const MinimapOptions& options, float content_width,
                uint32_t build_first, uint32_t build_last, uint32_t prefetch_lines);

    [[nodiscard]] const MinimapLine* line(uint32_t index) const;
    [[nodiscard]] const MinimapCacheStats& stats() const { return stats_; }

private:
    struct ContentKey {
        uint32_t buffer_revision = 0;
        uint32_t syntax_revision = 0;
        const void* syntax_provider = nullptr;
        std::string language;
        bool has_highlights = false;
        float column_width = 0.0f;
        float content_width = 0.0f;
        float min_segment_width = 0.0f;
        int max_segments_per_line = 0;
        int tab_columns = 0;
        int merge_gap_columns = 0;
        Color role_colors[kSyntaxRoleCount]{};
    };

    static bool same_key(const ContentKey& a, const ContentKey& b);
    static ContentKey make_key(const EditorBuffer& buffer, const SyntaxEngine& syntax,
                               const MinimapOptions& options, float content_width,
                               const MinimapPalette& palette);
    void prepare_window(EditorBuffer& buffer, const SyntaxEngine& syntax,
                        uint32_t first_line, uint32_t last_line);
    MinimapLine build_line(EditorBuffer& buffer, uint32_t line,
                           const MinimapOptions& options, float content_width) const;

    ContentKey key_{};
    bool key_valid_ = false;
    MinimapPalette palette_{};
    std::unordered_map<uint32_t, MinimapLine> lines_;
    MinimapCacheStats stats_;

    std::vector<SyntaxEngine::CaptureSpan> spans_;
    std::unordered_map<uint32_t, std::vector<const SyntaxEngine::CaptureSpan*>> by_line_;
    std::vector<const SyntaxEngine::CaptureSpan*> wide_;
    uint32_t window_first_ = 0;
    uint32_t window_last_ = 0;
    bool window_valid_ = false;
};

} // namespace bamboo::code_editor::logic::minimap
