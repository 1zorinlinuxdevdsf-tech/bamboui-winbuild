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

#include <bamboo/core/shortcuts.hpp>

namespace bamboo::shortcuts {

namespace {
constexpr uint32_t kAllShortcuts = shortcut_mask(Shortcut::SelectAll) |
                                   shortcut_mask(Shortcut::Copy) |
                                   shortcut_mask(Shortcut::Cut) |
                                   shortcut_mask(Shortcut::Paste);
uint32_t g_disabled = 0;
} // namespace

bool enabled(Shortcut shortcut) {
    return (g_disabled & shortcut_mask(shortcut)) == 0;
}

void set_enabled(Shortcut shortcut, bool value) {
    if (value) {
        g_disabled &= ~shortcut_mask(shortcut);
    } else {
        g_disabled |= shortcut_mask(shortcut);
    }
}

void set_all_enabled(bool value) { g_disabled = value ? 0 : kAllShortcuts; }

void reset() { g_disabled = 0; }

} // namespace bamboo::shortcuts
