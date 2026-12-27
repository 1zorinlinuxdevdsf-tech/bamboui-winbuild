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

#include <string_view>

namespace bamboo::input {

// Deepest node under the cursor.
NodeId hit_test(const Frame& frame, float x, float y);

// Link run under the cursor, if any. Used by both click and cursor feedback.
const LinkRegion* link_at(const Frame& frame, float x, float y);

// Text node under the cursor. Any text node can be selected; editable ones
// additionally receive the caret. Inputs have no extra child, so their whole
// field rect answers here.
NodeId text_at(const Frame& frame, float x, float y);

// Deepest node with hover paint under the cursor. Buttons expose this so the
// core can swap their hover style without rebuilding the tree.
NodeId hover_at(const Frame& frame, float x, float y);

// Deepest node with a click handler under the cursor.
NodeId clickable_at(const Frame& frame, float x, float y);

// Nearest node with an on_drag handler under the cursor. Tracks forward drags
// to their parent control (for example a slider thumb inside its track).
NodeId draggable_at(const Frame& frame, float x, float y);

// Deepest node that can be picked up (drag_item) under the cursor.
NodeId drag_source_at(const Frame& frame, float x, float y);

// Deepest drop target under the cursor that accepts this payload. Targets that
// belong to the gesture itself are skipped, so a card can be dragged onto
// another card without ever landing on its own subtree.
NodeId drop_target_at(const Frame& frame, float x, float y, std::string_view item,
                      std::string_view group);

// Resize grip under the cursor. The grip's nearest resizable parent owns the
// dimensions and receives the drag delta.
NodeId resize_grip_at(const Frame& frame, float x, float y);

// Split bar under the cursor. The host rebalances its two flow siblings.
NodeId splitter_at(const Frame& frame, float x, float y);

// Runs the nearest click handler under the cursor. Returns true if consumed.
bool dispatch_click(Frame& frame, float x, float y);

// Runs the nearest right-click handler under the cursor, reporting the press
// position in that node's local space. Returns true if consumed.
bool dispatch_right_click(Frame& frame, float x, float y);

// Runs every on_click_outside handler whose subtree does not contain the press:
// one press closes the open menu/popover it landed outside of. Handlers run
// after the traversal, so a handler may rebuild the frame. Returns true if any
// overlay was dismissed.
bool dispatch_click_outside(Frame& frame, float x, float y);

// Sends a normalized local position to a draggable node. Horizontal controls
// receive x; vertical controls receive y.
void dispatch_drag(Frame& frame, NodeId id, float x, float y);

// Drag gesture lifecycle around dispatch_drag: begin on the press, end on the
// release. Both pass the same normalized coordinate and are safe when the
// handler rebuilds the frame (the callback is copied first).
void dispatch_drag_begin(Frame& frame, NodeId id, float x, float y);
void dispatch_drag_end(Frame& frame, NodeId id, float x, float y);

// Nearest node under the cursor (including ancestors) with an on_double_click
// handler, or kInvalidNode.
NodeId double_clickable_at(const Frame& frame, float x, float y);

// Invokes the nearest on_double_click handler under the cursor. Returns true
// if one consumed the double-click.
bool dispatch_double_click(Frame& frame, float x, float y);

// Deepest scroll viewport under the cursor, on either axis. Used for wheel
// input: shift and sideways gestures scroll the horizontal axis.
NodeId scroll_at(const Frame& frame, float x, float y);

// Scroll viewport whose scrollbar lane is under the cursor. Hover mode keeps
// this hit area active while the bar is still invisible.
NodeId scrollbar_at(const Frame& frame, float x, float y);

// Scroll viewport whose thumb is under the cursor, for thumb dragging.
NodeId scrollbar_thumb_at(const Frame& frame, float x, float y);

// Same, for the horizontal bar a two-axis viewport draws at its bottom edge.
NodeId scrollbar_x_at(const Frame& frame, float x, float y);
NodeId scrollbar_x_thumb_at(const Frame& frame, float x, float y);

// The cursor to show over `hit` (the deepest node under the pointer), given
// the shape the host picked from what is there (`automatic`). The nearest
// ancestor that forces a shape (Node::cursor) replaces it; shapes disabled
// anywhere up the chain (Node::cursor_disabled) fall back to the arrow, and
// a disabled arrow hides the pointer. kInvalidNode returns `automatic`.
Cursor resolve_cursor(const Frame& frame, NodeId hit, Cursor automatic);

} // namespace bamboo::input
