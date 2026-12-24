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

#include "minimap_cache.hpp"

#include "../buffer/buffer.hpp"
#include "../syntax_client/syntax_engine.hpp"

#include <algorithm>
#include <cmath>

namespace bamboo::code_editor::logic::minimap {

namespace {

constexpr int kMinimapWideSpanLines = 64;
constexpr size_t kMaxUtf8BytesPerCodepoint = 4;
// Bound retained entries while scrolling through very large documents; the
// next sync refills only the visible window from the buffer (cheap, no
// shaping). 4096 lines is far above any realistic visible minimap window.
constexpr size_t kMinimapCacheMaxLines = 4096;
constexpr float kMinimapMinColumnWidth = 0.01f;

struct DecodedCodepoint {
    uint32_t value = 0;
    size_t length = 1;
};

DecodedCodepoint decode_utf8(std::string_view text, size_t at) {
    DecodedCodepoint out;
    if (at >= text.size()) return out;
    const auto byte = [&](size_t i) { return uint8_t(text[i]); };
    const uint8_t first = byte(at);
    if (first < 0x80) {
        out.value = first;
        out.length = 1;
        return out;
    }
    size_t length = 1;
    uint32_t value = first;
    if ((first & 0xE0) == 0xC0) {
        length = 2;
        value = first & 0x1F;
    } else if ((first & 0xF0) == 0xE0) {
        length = 3;
        value = first & 0x0F;
    } else if ((first & 0xF8) == 0xF0) {
        length = 4;
        value = first & 0x07;
    } else {
        out.value = first;
        out.length = 1;
        return out;
    }
    if (at + length > text.size()) {
        out.value = first;
        out.length = 1;
        return out;
    }
    for (size_t i = 1; i < length; ++i) {
        const uint8_t continuation = byte(at + i);
        if ((continuation & 0xC0) != 0x80) {
            out.value = first;
            out.length = 1;
            return out;
        }
        value = (value << 6) | (continuation & 0x3F);
    }
    out.value = value;
    out.length = length;
    return out;
}

bool is_whitespace(uint32_t codepoint) {
    return codepoint == ' ' || codepoint == '\r' || codepoint == '\n' ||
           codepoint == '\f' || codepoint == '\v';
}

} // namespace

void MinimapCache::reset() {
    key_valid_ = false;
    key_ = ContentKey{};
    lines_.clear();
    spans_.clear();
    by_line_.clear();
    wide_.clear();
    window_valid_ = false;
    stats_ = MinimapCacheStats{};
}

bool MinimapCache::same_key(const ContentKey& a, const ContentKey& b) {
    if (a.buffer_revision != b.buffer_revision ||
        a.syntax_revision != b.syntax_revision ||
        a.syntax_provider != b.syntax_provider || a.language != b.language ||
        a.has_highlights != b.has_highlights || a.column_width != b.column_width ||
        a.content_width != b.content_width ||
        a.min_segment_width != b.min_segment_width ||
        a.max_segments_per_line != b.max_segments_per_line ||
        a.tab_columns != b.tab_columns ||
        a.merge_gap_columns != b.merge_gap_columns) {
        return false;
    }
    for (int i = 0; i < kSyntaxRoleCount; ++i) {
        if (!minimap_color_equal(a.role_colors[i], b.role_colors[i])) return false;
    }
    return true;
}

MinimapCache::ContentKey MinimapCache::make_key(const EditorBuffer& buffer,
                                                const SyntaxEngine& syntax,
                                                const MinimapOptions& options,
                                                float content_width,
                                                const MinimapPalette& palette) {
    ContentKey key;
    key.buffer_revision = buffer.revision();
    key.syntax_revision = syntax.parsed_revision();
    key.syntax_provider = syntax.provider();
    key.language = syntax.language_id();
    key.has_highlights = syntax.has_highlights();
    key.column_width = std::max(options.column_width, kMinimapMinColumnWidth);
    key.content_width = std::max(0.0f, content_width);
    key.min_segment_width = std::max(0.0f, options.min_segment_width);
    key.max_segments_per_line = std::max(1, options.max_segments_per_line);
    key.tab_columns = std::max(1, options.tab_columns);
    key.merge_gap_columns = std::max(0, options.merge_gap_columns);
    for (int i = 0; i < kSyntaxRoleCount; ++i) key.role_colors[i] = palette.roles[i];
    return key;
}

void MinimapCache::sync(EditorBuffer& buffer, const SyntaxEngine& syntax,
                        const Theme& theme, const MinimapOptions& options,
                        float content_width, uint32_t first_line,
                        uint32_t last_line) {
    ensure(buffer, syntax, theme, options, content_width, first_line, last_line, 0);
}

void MinimapCache::ensure(EditorBuffer& buffer, const SyntaxEngine& syntax,
                          const Theme& theme, const MinimapOptions& options,
                          float content_width, uint32_t build_first,
                          uint32_t build_last, uint32_t prefetch_lines) {
    const MinimapPalette palette = resolve_minimap_palette(theme, options);
    ContentKey next =
        make_key(buffer, syntax, options, content_width, palette);
    if (!key_valid_ || !same_key(key_, next)) {
        key_ = std::move(next);
        key_valid_ = true;
        lines_.clear();
        spans_.clear();
        by_line_.clear();
        wide_.clear();
        window_valid_ = false;
        // Per-generation stats: generation counts invalidations; lines_built
        // and cache_hits report the work done for the current content key.
        ++stats_.generation;
        stats_.lines_built = 0;
        stats_.cache_hits = 0;
        stats_.window_prepares = 0;
        stats_.syntax_queries = 0;
    }
    palette_ = palette;

    const uint32_t total = buffer.line_count();
    if (build_first >= build_last || build_first >= total) {
        stats_.cached_lines = lines_.size();
        return;
    }
    build_last = std::min(build_last, total);

    // Keep syntax buckets for a prefetched neighborhood around the built
    // window. Only re-query when the built window leaves that span; newly
    // revealed lines inside it reuse the existing capture buckets.
    if (!window_valid_ || build_first < window_first_ || build_last > window_last_) {
        const uint32_t query_first =
            build_first > prefetch_lines ? build_first - prefetch_lines : 0u;
        const uint32_t query_last =
            std::min(total, build_last + prefetch_lines);
        prepare_window(buffer, syntax, query_first, query_last);
    }

    if (lines_.size() >= kMinimapCacheMaxLines) lines_.clear();
    for (uint32_t line_index = build_first; line_index < build_last; ++line_index) {
        const auto found = lines_.find(line_index);
        if (found != lines_.end()) {
            ++stats_.cache_hits;
            continue;
        }
        lines_.emplace(line_index,
                       build_line(buffer, line_index, options, content_width));
        ++stats_.lines_built;
    }
    stats_.cached_lines = lines_.size();
}

void MinimapCache::prepare_window(EditorBuffer& buffer, const SyntaxEngine& syntax,
                                  uint32_t first_line, uint32_t last_line) {
    spans_.clear();
    by_line_.clear();
    wide_.clear();
    window_first_ = first_line;
    window_last_ = last_line;
    window_valid_ = true;
    ++stats_.window_prepares;
    if (!syntax.has_highlights() || first_line >= last_line) return;

    const uint32_t start = buffer.line_start(first_line);
    const uint32_t end = buffer.line_end(last_line - 1);
    ++stats_.syntax_queries;
    spans_ = syntax.highlights_in(start, end);
    for (const auto& span : spans_) {
        if (span.end <= span.start) continue;
        const uint32_t l0 = buffer.line_of_offset(span.start);
        const uint32_t l1 = buffer.line_of_offset(span.end - 1);
        if (l1 < first_line || l0 >= last_line) continue;
        const uint32_t a = std::max(l0, first_line);
        const uint32_t b = std::min(l1, last_line - 1);
        if (b - a > uint32_t(kMinimapWideSpanLines)) {
            wide_.push_back(&span);
            continue;
        }
        for (uint32_t line = a; line <= b; ++line) by_line_[line].push_back(&span);
    }
}

MinimapLine MinimapCache::build_line(EditorBuffer& buffer, uint32_t line,
                                     const MinimapOptions& options,
                                     float content_width) const {
    MinimapLine out;
    if (content_width <= 0.0f) return out;

    const std::string text = buffer.line_text(line);
    if (text.empty()) return out;

    const uint32_t line_start = buffer.line_start(line);
    const float column_width = std::max(options.column_width, kMinimapMinColumnWidth);
    const float min_segment_width = std::max(0.0f, options.min_segment_width);
    const int max_segments = std::max(1, options.max_segments_per_line);
    const int tab_columns = std::max(1, options.tab_columns);
    const uint32_t merge_gap_columns = uint32_t(std::max(0, options.merge_gap_columns));

    // Cap work on pathological lines: only columns that can fit in the lane
    // matter, so a 200k-character line costs the same as a normal one.
    const int max_columns =
        std::max(1, int(std::ceil(content_width / column_width)));
    const size_t scan_limit = std::min(
        text.size(), size_t(max_columns) * kMaxUtf8BytesPerCodepoint);

    std::vector<const SyntaxEngine::CaptureSpan*> line_spans;
    std::vector<uint32_t> cuts;
    cuts.reserve(8);
    cuts.push_back(0);
    cuts.push_back(uint32_t(scan_limit));

    auto collect_spans = [&](const std::vector<const SyntaxEngine::CaptureSpan*>& list) {
        for (const SyntaxEngine::CaptureSpan* span : list) {
            if (!span || span->end <= line_start ||
                span->start >= line_start + uint32_t(scan_limit)) {
                continue;
            }
            line_spans.push_back(span);
            const uint32_t a = std::max(span->start, line_start) - line_start;
            const uint32_t b =
                std::min(span->end, line_start + uint32_t(scan_limit)) - line_start;
            if (b > a) {
                cuts.push_back(a);
                cuts.push_back(b);
            }
        }
    };
    const auto bucket = by_line_.find(line);
    if (bucket != by_line_.end()) collect_spans(bucket->second);
    if (!wide_.empty()) collect_spans(wide_);

    std::sort(cuts.begin(), cuts.end());
    cuts.erase(std::unique(cuts.begin(), cuts.end()), cuts.end());

    out.segments.reserve(4);
    bool open = false;
    Color open_color{};
    uint32_t open_start_col = 0;
    uint32_t open_cols = 0;
    uint32_t col = 0;
    uint32_t pending_gap = 0;
    bool stop = false;

    auto flush = [&]() {
        if (!open) {
            pending_gap = 0;
            return;
        }
        float x = float(open_start_col) * column_width;
        float w = float(open_cols) * column_width;
        if (w < min_segment_width) w = min_segment_width;
        if (x < content_width && w > 0.0f) {
            if (x + w > content_width) w = content_width - x;
            if (w > 0.0f) out.segments.push_back(MinimapSegment{x, w, open_color});
        }
        open = false;
        open_cols = 0;
        pending_gap = 0;
    };

    for (size_t cut = 0; cut + 1 < cuts.size() && !stop; ++cut) {
        const uint32_t a = cuts[cut];
        const uint32_t b = cuts[cut + 1];
        if (b <= a || a >= scan_limit) continue;

        const SyntaxEngine::CaptureSpan* best = nullptr;
        const uint32_t abs_a = line_start + a;
        const uint32_t abs_b = line_start + b;
        for (const SyntaxEngine::CaptureSpan* span : line_spans) {
            if (span->start <= abs_a && abs_b <= span->end &&
                (!best || (span->end - span->start) <= (best->end - best->start))) {
                best = span;
            }
        }
        const SyntaxRole role = best ? syntax_role_for(best->name) : SyntaxRole::Default;
        const Color color = palette_.role_color(role);

        size_t at = a;
        while (at < b && at < scan_limit && col < uint32_t(max_columns)) {
            const DecodedCodepoint cp = decode_utf8(text, at);
            at += cp.length;
            if (cp.value == '\t') {
                flush();
                col += uint32_t(tab_columns);
                continue;
            }
            if (is_whitespace(cp.value)) {
                ++col;
                if (open) ++pending_gap;
                continue;
            }
            if (col >= uint32_t(max_columns)) break;
            if (open && minimap_color_equal(open_color, color) &&
                pending_gap <= merge_gap_columns &&
                open_start_col + open_cols + pending_gap == col) {
                open_cols += pending_gap + 1;
                pending_gap = 0;
            } else {
                flush();
                if (int(out.segments.size()) >= max_segments) {
                    stop = true;
                    break;
                }
                open = true;
                open_color = color;
                open_start_col = col;
                open_cols = 1;
                pending_gap = 0;
            }
            ++col;
        }
    }
    flush();
    return out;
}

const MinimapLine* MinimapCache::line(uint32_t index) const {
    const auto it = lines_.find(index);
    return it == lines_.end() ? nullptr : &it->second;
}

} // namespace bamboo::code_editor::logic::minimap
