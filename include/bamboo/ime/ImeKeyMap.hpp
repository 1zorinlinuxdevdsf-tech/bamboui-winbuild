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

namespace bamboo::ime {

// Platform-neutral key mapping helpers. GLFW key codes -> X11 keysyms (used by
// IBus/XIM) and modifier bits -> IBus modifier mask. The static table is the
// fallback when no X11 display is available; callers with a display can fill
// ImeKeyEvent::keyval from it or let keyval_from_key() derive a portable value.
inline constexpr uint32_t kKeyvalVoidSymbol = 0xFFFFFFu;

// IBus modifier mask bits (mirrors IBusModifierType).
inline constexpr uint32_t kIbusShiftMask = 1u << 0;
inline constexpr uint32_t kIbusLockMask = 1u << 1;
inline constexpr uint32_t kIbusControlMask = 1u << 2;
inline constexpr uint32_t kIbusMod1Mask = 1u << 3;
inline constexpr uint32_t kIbusMod4Mask = 1u << 6;
inline constexpr uint32_t kIbusSuperMask = 1u << 26;

// GLFW uses mods bits 0x1 shift, 0x2 ctrl, 0x4 alt, 0x8 super.
inline constexpr int kModShift = 0x1;
inline constexpr int kModControl = 0x2;
inline constexpr int kModAlt = 0x4;
inline constexpr int kModSuper = 0x8;

[[nodiscard]] uint32_t keyval_from_key(int glfw_key, int mods);
[[nodiscard]] uint32_t ibus_state_from_mods(int mods);
[[nodiscard]] bool keyval_is_printable(uint32_t keyval);

// Best-effort layout-aware keysym through X11 when a Display* is available.
// Resolved dynamically (libX11 is not a link dependency of the core). Returns
// 0 when unavailable; callers fall back to keyval_from_key().
[[nodiscard]] uint32_t keyval_from_x11_display(void* x11_display, int x11_keycode,
                                               int mods);

} // namespace bamboo::ime
