#pragma once
// Element picking, the way a browser's inspector works: the window arms the
// picker, the app outlines whatever the pointer is over, and a click selects it.

#include <bamboo/core/frame.hpp>
#include <string>

namespace bamboo::devtools::detail {

[[nodiscard]] bool picking();
void set_picking(bool on);

[[nodiscard]] NodeId hovered();
[[nodiscard]] NodeId selected();
void select(NodeId id);

[[nodiscard]] bool layout_overlay();
void set_layout_overlay(bool on, bool notify_window = true);

// Deepest painted element under the point, ignoring the inspector's own chrome
// and anything scrolled out of a clipping ancestor.
[[nodiscard]] NodeId pick(const Frame& frame, float x, float y);

// Appends the highlight chrome for the hovered and selected elements. Runs
// before layout so the badge is measured with the rest of the frame, using the
// rectangles resolved by the previous one (one frame behind the pointer).
void chrome(Frame& frame);

// Resolves hover and selection against the frame that was just laid out.
// Returns true when either moved, so the caller rebuilds to move the chrome.
bool track(const Frame& frame, float x, float y, bool pointer_inside);

// Applies the commands the window queued. Returns true when something changed.
bool handle_commands();

void reset();

} // namespace bamboo::devtools::detail
