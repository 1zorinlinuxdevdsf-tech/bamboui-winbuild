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

#include <string>
#include <vector>

namespace bamboo {

// Element inspector: a textual dump of the laid-out tree and a hit path for a
// point. Pure reads of the Frame, so they work without a window (tests, CI
// captures) and never mutate it.
struct InspectOptions {
    // Nodes deeper than this are folded into "...".
    int max_depth = 64;
    // Text longer than this is cut with an ellipsis.
    size_t max_text = 48;
    // Print nodes with a zero-sized rect too.
    bool include_collapsed = true;
    // Prepend one `update=<mode>` line (global/structural/layout-incremental/
    // paint(bindings)/manual) describing how the frame was produced.
    bool show_update_mode = false;
};

// One line per node, indented by depth:
//   id=12 div (0,0,200,100) bg=#221111 text="Hola"
std::string inspect_tree(const Frame& frame, InspectOptions options = {},
                         NodeId root = kInvalidNode);

// Header describing the update mode of the frame ("update=<mode>").
std::string inspect_update_mode(const Frame& frame);

// Root-to-leaf path of the deepest node whose rect contains (x, y), paint
// order applied (later siblings win). Empty when nothing contains the point.
std::vector<NodeId> inspect_path_at(const Frame& frame, float x, float y);

} // namespace bamboo
