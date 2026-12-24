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
#include <bamboo/core/frame.hpp>
#include <bamboo/ui/style.hpp>

#include <cstdint>
#include <vector>

namespace bamboo::retained {

// How a frame's changes are allowed to be applied.
enum class ChangeClass : uint8_t {
    None,       // nothing observable changed
    Paint,      // only paint state changed: layout can be skipped/reused
    Layout,     // layout-affecting state changed (possibly localized)
    Structural, // node count/key/order changed: full relayout
    Global,     // viewport/font/theme layout context changed: full relayout
};

enum class LayoutMode : uint8_t {
    Skip,        // every box/measurement from the previous frame is reused
    Incremental, // only the listed fixed-box roots are re-laid out
    Full,        // full layout::compute()
};

struct LayoutContext {
    float width = 0.0f;
    float height = 0.0f;
    float scale = 1.0f;
    uint64_t font_generation = 0;
    float theme_font_size = 0.0f;

    [[nodiscard]] bool operator==(const LayoutContext& o) const {
        return width == o.width && height == o.height && scale == o.scale &&
               font_generation == o.font_generation &&
               theme_font_size == o.theme_font_size;
    }
};

struct Analysis {
    ChangeClass change = ChangeClass::None;
    LayoutMode mode = LayoutMode::Full;
    // Fixed-box roots to relayout when mode == Incremental (preorder, disjoint).
    std::vector<NodeId> relayout_roots{};
    size_t layout_dirty = 0;
    size_t paint_dirty = 0;
};

// Debug-only checker for the legacy manual Ui::set_paint_update() callback.
// It captures layout signatures/geometry before the callback and reports
// mutations that break paint-only assumptions: layout-affecting fields or
// structure changed, text metrics changed outside a constrained/fixed box, or
// geometry changed outside an unchanged fixed-size ancestor. Uses the same
// retained signatures/classification as RetainedScene; generic, no keys or
// scene names are special-cased. Only called when BAMBOO_PAINT_AUDIT is on.
class PaintAudit {
public:
    void capture(const Frame& frame, NodeId root, uint64_t generation);
    // Returns the number of paint-only violations found. When emit=true each
    // unique (generation, node, issue) is printed to stderr once (capped).
    [[nodiscard]] size_t check(const Frame& frame, NodeId root, uint64_t generation,
                               bool emit = true);
    void reset();

private:
    struct Saved {
        bool present = false;
        NodeId parent = kInvalidNode;
        uint64_t layout_core_hash = 0;
        uint64_t text_hash = 0;
        uint64_t structure_hash = 0;
        uint32_t child_count = 0;
        float measured_text_w = 0.0f;
        float measured_text_h = 0.0f;
        int text_lines = 0;
        float text_inner_w = 0.0f;
        Rect rect{};
    };
    std::vector<Saved> m_saved{};
    std::vector<uint64_t> m_seen{};
    uint64_t m_generation = 0;
    size_t m_emitted = 0;
    bool m_valid = false;
};

// Hash of the style fields that influence measure/arrange. Paint-only fields
// (colors, radii, shadows, opacity, transforms, effects...) are excluded.
[[nodiscard]] uint64_t layout_style_hash(const Style& style);
// Hash of every style field (layout + paint). Used by the binding engine to
// skip callbacks that wrote the same value back.
[[nodiscard]] uint64_t style_full_hash(const Style& style);

// Retained layout/dirty tracker for one window. It owns a compact snapshot of
// the previous frame (structural keys, layout hashes and layout-derived
// geometry/measurements) and never holds callbacks into app code.
class RetainedScene {
public:
    // Compares the freshly built frame with the previous snapshot, copies
    // reusable geometry for Skip/Incremental, and decides the layout mode.
    // Requires layout::resolve_inheritance() to have run on the frame.
    Analysis analyze(Frame& frame, NodeId root, const LayoutContext& context);

    // Captures the final geometry and signatures after layout/bindings. Call
    // after layout has completed (or after the skip path copied geometry).
    void finalize(const Frame& frame, NodeId root, const LayoutContext& context);

    void reset();
    [[nodiscard]] bool has_snapshot() const { return !m_entries.empty(); }
    [[nodiscard]] size_t node_count() const { return m_entries.size(); }

    struct Entry {
        uint64_t key_hash = 0;
        uint64_t path_hash = 0;
        uint64_t child_paths_hash = 0;
        uint64_t layout_hash = 0;
        uint64_t text_hash = 0;
        uint32_t child_count = 0;
        uint8_t kind = 0;
        Rect rect{};
        float measured_text_w = 0.0f;
        float measured_text_h = 0.0f;
        int text_lines = 0;
        float text_last_line_x = 0.0f;
        float text_last_line_y = 0.0f;
        float text_last_line_w = 0.0f;
        float text_last_line_h = 0.0f;
        float intrinsic_w = 0.0f;
        float intrinsic_h = 0.0f;
        float baseline = 0.0f;
        bool height_filled = false;
        Rect scrollbar_track{};
        Rect scrollbar_thumb{};
        Rect scrollbar_x_track{};
        Rect scrollbar_x_thumb{};
        float scroll_max = 0.0f;
        float scroll_content_h = 0.0f;
        float scroll_max_x = 0.0f;
        float scroll_content_w = 0.0f;
        bool scrollbar_visible = false;
        bool scrollbar_x_visible = false;
        float scroll_offset = 0.0f;
        float scroll_offset_x = 0.0f;
        float text_inner_w = 0.0f;
        std::vector<LinkRegion> links{};
    };

private:
    std::vector<Entry> m_entries{};
    LayoutContext m_context{};
    bool m_valid = false;
    // Reused working buffers to keep rebuilds allocation-free in steady state.
    std::vector<NodeId> m_order{};
    std::vector<uint64_t> m_hashes{};
    std::vector<uint64_t> m_text_hashes{};
    std::vector<uint64_t> m_path_hashes{};
    std::vector<uint64_t> m_child_hashes{};
};

} // namespace bamboo::retained
