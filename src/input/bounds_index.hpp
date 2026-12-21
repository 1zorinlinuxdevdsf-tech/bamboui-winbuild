#pragma once
#include <bamboo/core/frame.hpp>
#include <cstdint>
#include <vector>

namespace bamboo::input {

// Per-frame subtree bounds: the union of every rect in a subtree, including
// absolutely positioned descendants that escape their parents. Hit-testing
// walks the tree top-down; when a subtree's bounds miss the pointer nothing
// inside it can contain a hit, so the whole branch is skipped instead of
// visited. Rebuilt only when the frame or its layout actually changes.
class BoundsIndex {
public:
    void ensure(const Frame& frame);
    [[nodiscard]] bool contains(NodeId id, float x, float y) const {
        return id < m_bounds.size() && m_bounds[id].contains(x, y);
    }
    // Bounds of absolutely positioned descendants only (menus hanging
    // below a short row). Hit-testing may descend into a flow child when
    // the point lands in this set even if the child box itself misses it.
    [[nodiscard]] bool absolute_contains(NodeId id, float x, float y) const;

private:
    uint32_t m_generation = 0xFFFFFFFFu;
    uint32_t m_layout_epoch = 0xFFFFFFFFu;
    uint32_t m_node_count = 0xFFFFFFFFu;
    std::vector<Rect> m_bounds;
    std::vector<Rect> m_absolute_bounds;
};

} // namespace bamboo::input
