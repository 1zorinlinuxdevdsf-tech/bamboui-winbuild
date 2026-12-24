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

namespace bamboo::layout {

// Measures and arranges the whole frame. Text nodes are measured through the
// text stack; containers implement Flex (row/column, wrap, grow, CSS shrink,
// gap, padding, alignment, relative/absolute children), Block and Grid.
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

// Relayouts only the subtrees whose nodes carry Node::layout_dirty (set via
// Element::layout_dirty()), climbing each dirty node to its nearest ancestor
// with definite width and height (px/pct, unchanged outer box). Nodes outside
// those dirty subtrees keep their measure memo and rects untouched (their
// measure_calls do not increase). Returns false when nothing is dirty, the
// frame was not measured for this generation/shape, or a dirty node has no
// definite-size ancestor; in that case the caller must fall back to compute().
// On success all dirty flags are consumed, layout hooks run for the relaid
// subtrees and layout_epoch is bumped once. Limits: the dirty subtree's outer
// box must not change (resize/reposition it or call compute()), and ancestors
// that depend on its baseline should not be baseline-aligned.
bool relayout_dirty(Frame& frame, NodeId root, float scale);

// Relayouts one layout-animated node (width/height/padding/margin/inset/gap/
// flex children/font-size) in place: derives its outer box from Style against
// its base rect captured in Node::css_layout_base, measures and arranges only
// that subtree, and never re-measures siblings. Returns false when the frame
// was not measured for this generation/shape or the node is invalid.
bool relayout_animated_node(Frame& frame, NodeId id, float scale);

// Moves an already-laid-out scroll viewport to a new offset without measuring
// or arranging anything: every descendant rect shifts by the delta and the
// scrollbar thumb follows. Returns true when the offset actually changed.
bool set_scroll_offset(Frame& frame, NodeId id, float offset, float offset_x = 0.0f);

// Eases every animating scroll viewport toward its target by one time step.
// The host calls this once per frame while it returns true and then paints the
// same tree: a wheel gesture never pays for layout again.
bool step_scroll(Frame& frame, float dt_seconds);

} // namespace bamboo::layout
