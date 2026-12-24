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

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace bamboo {

// Paint layer a picked-up node moves to while it follows the pointer. Below
// kOverlayIndex, so an open modal still covers a drag in progress.
inline constexpr int kDragLayer = 900;

// Which half of the node under the pointer the drop lands in. A target that
// reorders a list (a tab strip, a song queue) inserts before or after it.
enum class DropSide : uint8_t { None, Before, After };

// What a drop target receives. The keys are strings, never NodeIds: the tree is
// rebuilt between frames and a gesture outlives every one of those builds.
struct DropEvent {
    // Key of the item that was grabbed.
    std::string item{};
    // Its group, empty when the item travels alone.
    std::string group{};
    // Every key in the gesture, the grabbed one included. Dropping any member
    // of a group lands the whole group.
    std::vector<std::string> items{};
    // Node::key of the target that accepted the drop, empty when it has none.
    std::string target{};
    // Release point in window space, plus the travel since the press.
    float x = 0.0f;
    float y = 0.0f;
    float dx = 0.0f;
    float dy = 0.0f;
    // Half of the target under the pointer at release.
    DropSide side = DropSide::None;

    [[nodiscard]] float distance() const;
};

// Live drag of one window. It lives in the host, not in the frame, so a rebuild
// mid-gesture keeps the payload, and it walks the tree by key instead of by id.
struct DragSession {
    // How far the pointer must travel before a press becomes a drag. Below it
    // the press stays a click, so a draggable card is still clickable.
    static constexpr float kThreshold = 4.0f;

    bool active = false;
    bool moved = false;
    // Grabbed item and its group (empty for a solo item).
    std::string item{};
    std::string group{};
    // Key of the drop target under the pointer, and its node while the frame
    // that resolved it is still the current one.
    std::string target{};
    // Half of that target the pointer is over (left/right of its center).
    DropSide side = DropSide::None;
    std::vector<std::string> items{};
    NodeId source_node = kInvalidNode;
    NodeId target_node = kInvalidNode;
    float start_x = 0.0f;
    float start_y = 0.0f;
    // Grab offset inside the source box: a one-axis item keeps that point
    // under the cursor even after a live reorder moves its layout slot.
    float grab_x = 0.0f;
    float grab_y = 0.0f;
    float x = 0.0f;
    float y = 0.0f;

    [[nodiscard]] float dx() const { return x - start_x; }
    [[nodiscard]] float dy() const { return y - start_y; }

    // True when the node is part of the payload: same group, or the grabbed
    // key when there is no group.
    [[nodiscard]] bool travels(const Node& node) const;

    // Picks up `source` and every node that shares its group. (px, py) is the
    // press point, so dx/dy measure real travel and not the node's origin.
    void begin(const Frame& frame, NodeId source, float px, float py);

    // Moves the gesture, resolves the target under the pointer and returns
    // true when this call crossed the drag threshold.
    bool update(const Frame& frame, float px, float py);

    void reset();
};

namespace dragdrop {

// Read-only view on the window's gesture, for anything that builds an Element
// and wants to paint the drag: a card can dim itself while `moving(key)` and a
// lane can light up when `target() == its key`.
[[nodiscard]] bool active();
[[nodiscard]] std::string_view item();
[[nodiscard]] std::string_view group();
[[nodiscard]] std::string_view target();
[[nodiscard]] DropSide side();
[[nodiscard]] const std::vector<std::string>& items();
[[nodiscard]] bool moving(std::string_view key_or_group);
[[nodiscard]] float dx();
[[nodiscard]] float dy();
// Pointer position in window space, so a target can split itself in halves
// (a tab strip shows the drop line before or after the node under the pointer).
[[nodiscard]] float x();
[[nodiscard]] float y();

// Matching rule shared by the hit test and the elements themselves: an empty
// spec or "*" accepts everything, otherwise a comma or space separated list of
// item keys and group names. A token ending in '*' accepts a payload namespace
// ("tab\n*" admits every tab), so other drags fall through to the target
// below instead of being swallowed by the strip.
[[nodiscard]] bool accepts(std::string_view spec, std::string_view item,
                           std::string_view group);

// True when the node is one of the items travelling right now.
[[nodiscard]] bool carries(const Node& node);

} // namespace dragdrop

namespace detail {

// Installed by App::run. Without a window the session is inert, so headless
// builds can link and call these helpers.
DragSession& drag_session();
void set_drag_session(DragSession* session);

} // namespace detail

} // namespace bamboo
