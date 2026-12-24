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

#include "../buffer/buffer.hpp"
#include "../selection/selection.hpp"

#include <cstdint>
#include <string>
#include <string_view>

namespace bamboo::code_editor::logic {

// UTF-8 codepoint stepping over a materialized text view.
uint32_t utf8_prev_offset(std::string_view text, uint32_t pos);
uint32_t utf8_next_offset(std::string_view text, uint32_t pos);
uint32_t word_left_offset(std::string_view text, uint32_t pos);
uint32_t word_right_offset(std::string_view text, uint32_t pos);

// Vertical goal column (byte column) remembered across consecutive
// up/down/page motions; reset by any other motion or edit. Owned by the
// caller state, threaded through apply_motion.
struct MotionState {
    uint32_t goal_column = 0;
    bool goal_valid = false;
};

enum class Motion {
    Left,
    Right,
    WordLeft,
    WordRight,
    LineStart,
    LineEnd,
    Up,
    Down,
    PageUp,
    PageDown,
};

// Moves the caret (and extends the selection when `extend`). `page_lines`
// is the PageUp/PageDown distance in lines.
void apply_motion(EditorBuffer& buffer, Selection& selection, MotionState& motion,
                  Motion kind, bool extend, uint32_t page_lines);

} // namespace bamboo::code_editor::logic
