#include "bounds_index.hpp"

#include <algorithm>

namespace bamboo::input {

namespace {

Rect union_rect(const Rect& a, const Rect& b) {
    const float x0 = std::min(a.x, b.x);
    const float y0 = std::min(a.y, b.y);
    const float x1 = std::max(a.x + a.w, b.x + b.w);
    const float y1 = std::max(a.y + a.h, b.y + b.h);
    return Rect{x0, y0, x1 - x0, y1 - y0};
}

Rect subtree_bounds(const Frame& frame, NodeId id, std::vector<Rect>& out) {
    // A few px of slack: scrollbar lanes and thumbs answer a couple of pixels
    // outside their node's box.
    Rect bounds = frame.node(id).rect;
    bounds.x -= 4.0f;
    bounds.y -= 4.0f;
    bounds.w += 8.0f;
    bounds.h += 8.0f;
    for (const NodeId child : frame.node(id).children) {
        bounds = union_rect(bounds, subtree_bounds(frame, child, out));
    }
    out[id] = bounds;
    return bounds;
}

} // namespace

void BoundsIndex::ensure(const Frame& frame) {
    if (m_generation == frame.generation() && m_layout_epoch == frame.layout_epoch() &&
        m_node_count == frame.node_count()) {
        return;
    }
    m_generation = frame.generation();
    m_layout_epoch = frame.layout_epoch();
    m_node_count = frame.node_count();
    m_bounds.assign(frame.node_count(), Rect{});
    if (frame.root() != kInvalidNode) subtree_bounds(frame, frame.root(), m_bounds);
}

} // namespace bamboo::input
