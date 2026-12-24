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
#include <functional>
#include <string_view>

namespace bamboo {

/**
 * Platform-level global keyboard hooks.
 *
 * BamboUI deliberately does not ship a keymap, command registry or chord
 * engine: those are application policy. This header is the low-level window
 * hook a host builds its own global shortcut system on top of.
 *
 * Handlers run in registration order in the CAPTURE phase: before the focused
 * surface (`Element::focusable`), editable fields and the core editing
 * shortcuts (copy/paste/select-all). A handler that returns `handled = true`
 * consumes the event for every later stage. `suppress_text` additionally drops
 * the character event produced by that key, which is what a "press a key to
 * record a shortcut" UI needs.
 *
 * Everything runs on the UI thread. Key codes use the GLFW numbering
 * (`GLFW_KEY_*`) so hosts can share constants with the code editor API, but
 * this header does not include GLFW.
 */
enum class KeyMod : int {
    Shift = 1 << 0,
    Control = 1 << 1,
    Alt = 1 << 2,
    Super = 1 << 3,
};

/** GLFW-compatible key action values. Only Press/Repeat reach the hooks. */
enum class KeyAction : int {
    Press = 1,
    Repeat = 3,
};

struct GlobalKeyEvent {
    /** GLFW_KEY_* value. */
    int key = 0;
    int scancode = 0;
    /** GLFW-compatible action: KeyAction::Press or KeyAction::Repeat. */
    int action = int(KeyAction::Press);
    /** Bitmask of KeyMod values (GLFW_MOD_* numbering). */
    int mods = 0;

    [[nodiscard]] bool pressed() const { return action == int(KeyAction::Press); }
    [[nodiscard]] bool repeat() const { return action == int(KeyAction::Repeat); }
    [[nodiscard]] bool shift() const { return (mods & int(KeyMod::Shift)) != 0; }
    [[nodiscard]] bool ctrl() const { return (mods & int(KeyMod::Control)) != 0; }
    [[nodiscard]] bool alt() const { return (mods & int(KeyMod::Alt)) != 0; }
    [[nodiscard]] bool super() const { return (mods & int(KeyMod::Super)) != 0; }
};

struct KeyResult {
    /** Consume the event: no focused surface, field or core shortcut sees it. */
    bool handled = false;
    /**
     * Drop the character event produced by this key. Only meaningful when
     * `handled` is true. Handlers should set it when they consume a printable
     * key (for example while recording a new binding); modifier-only chords
     * such as Ctrl+S do not produce a character and can leave it false.
     */
    bool suppress_text = false;
};

using GlobalKeyHandler = std::function<KeyResult(const GlobalKeyEvent&)>;
using GlobalKeyHandlerId = uint64_t;

} // namespace bamboo
