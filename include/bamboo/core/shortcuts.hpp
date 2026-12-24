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

// Core editing shortcuts handled by the host. They can be disabled globally or
// per node (for example, `input.disable_shortcut(Shortcut::SelectAll)`).
enum class Shortcut : uint8_t {
    SelectAll = 0,
    Copy = 1,
    Cut = 2,
    Paste = 3,
};

[[nodiscard]] constexpr uint32_t shortcut_mask(Shortcut shortcut) {
    return 1u << static_cast<uint32_t>(shortcut);
}

namespace shortcuts {

[[nodiscard]] bool enabled(Shortcut shortcut);
void set_enabled(Shortcut shortcut, bool enabled);
void set_all_enabled(bool enabled);
void reset();

} // namespace shortcuts

} // namespace bamboo
