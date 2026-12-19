#pragma once
#include <bamboo/core/frame.hpp>

namespace bamboo::layout {

// Measures and arranges the whole frame. Text nodes are measured through the
// text stack; containers implement a flexbox subset (row/column, wrap, grow,
// gap, padding, alignment, absolute children).
void compute(Frame& frame, NodeId root, float width, float height, float scale);

// Resolves inherited font/size/text color on every node without measuring or
// arranging. Always run before retained-scene analysis and paint-only updates.
void resolve_inheritance(Frame& frame, NodeId root);

// Runs the per-node on_layout hooks of the current tree.
void run_layout_hooks(Frame& frame, NodeId root);

// Relayouts one fixed box subtree in place at its current rect. The caller is
// responsible for having copied preserved node state and for the box being
// layout-isolated (definite width/height, unchanged outer properties).
// Returns false when the box is degenerate and full layout should be used.
bool relayout_subtree(Frame& frame, NodeId root, float scale);

// Moves an already-laid-out scroll viewport to a new offset without measuring
// or arranging anything: every descendant rect shifts by the delta and the
// scrollbar thumb follows. Returns true when the offset actually changed.
bool set_scroll_offset(Frame& frame, NodeId id, float offset, float offset_x = 0.0f);

// Eases every animating scroll viewport toward its target by one time step.
// The host calls this once per frame while it returns true and then paints the
// same tree: a wheel gesture never pays for layout again.
bool step_scroll(Frame& frame, float dt_seconds);

} // namespace bamboo::layout
