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
#include <cstdint>

namespace bamboo {

enum class PointerButton : uint8_t { None, Left, Right, Middle };
enum class PointerAction : uint8_t { Move, Down, Up, Leave, Scroll };

struct PointerEvent {
    PointerAction action = PointerAction::Move;
    PointerButton button = PointerButton::None;
    float x = 0.0f;
    float y = 0.0f;
    float dx = 0.0f;
    float dy = 0.0f;
    bool shift = false;
    bool ctrl = false;
    bool alt = false;
};

struct KeyEvent {
    int key = 0;
    uint32_t codepoint = 0;
    bool is_char = false;
    bool shift = false;
    bool ctrl = false;
    bool alt = false;
};

} // namespace bamboo
