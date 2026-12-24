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
#include <bamboo/ui/style.hpp>

#include <string>

namespace bamboo::dragdrop {

// A behavior, not a widget: `mode` says whether the box can be picked up, can
// receive items, or both. The box itself is transparent by default, so the same
// props can decorate an existing component instead of wrapping a new one.
struct DragDropProps {
    // "drag" | "drop" | "both". A "both" box can be dropped on itself… never:
    // the gesture skips the items it is carrying, so A only lands on B.
    std::string mode = "both";
    // Payload identity. Targets receive it in DropEvent::item, and two boxes
    // with the same `group` always travel together.
    std::string key{};
    std::string group{};
    // Accepted payloads for the "drop" side: "*" for anything, or a comma
    // separated list of keys and groups.
    std::string accepts = "*";
    bool enabled = true;

    // ── box ────────────────────────────────────────────────────────────────
    // A zero width fills the parent box; zero height hugs the content.
    float width = 0.0f;
    float height = 0.0f;
    float padding = 0.0f;
    float gap = 0.0f;
    std::string direction = "column"; // row | column
    std::string align = "stretch";    // start | center | end | stretch
    std::string justify = "start";    // start | center | end | space_between | space_around

    // Paint. Empty background keeps the box invisible, which is the point for a
    // wrapper: only the drag/drop behavior is added.
    std::string background{};
    bool border = false;
    float border_width = 1.0f;
    std::string border_color{};
    float radius = 0.0f;
    bool clip = false;
};

} // namespace bamboo::dragdrop
