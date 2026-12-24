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

#include <bamboo/ime/ImeKeyMap.hpp>

#if defined(__linux__)
#include <dlfcn.h>
#endif
#include <cstdint>

namespace bamboo::ime {

namespace {

struct KeyEntry {
    int glfw;
    uint32_t keyval;
    uint32_t shifted;
};

// GLFW key code -> X11 keysym (unshifted, shifted). GLFW codes mirror the
// classic ASCII layout for letters/digits; special keys use their XKB keysyms.
constexpr KeyEntry kKeys[] = {
    {'A', 0x61, 0x41}, {'B', 0x62, 0x42}, {'C', 0x63, 0x43}, {'D', 0x64, 0x44},
    {'E', 0x65, 0x45}, {'F', 0x66, 0x46}, {'G', 0x67, 0x47}, {'H', 0x68, 0x48},
    {'I', 0x69, 0x49}, {'J', 0x6A, 0x4A}, {'K', 0x6B, 0x4B}, {'L', 0x6C, 0x4C},
    {'M', 0x6D, 0x4D}, {'N', 0x6E, 0x4E}, {'O', 0x6F, 0x4F}, {'P', 0x70, 0x50},
    {'Q', 0x71, 0x51}, {'R', 0x72, 0x52}, {'S', 0x73, 0x53}, {'T', 0x74, 0x54},
    {'U', 0x75, 0x55}, {'V', 0x76, 0x56}, {'W', 0x77, 0x57}, {'X', 0x78, 0x58},
    {'Y', 0x79, 0x59}, {'Z', 0x7A, 0x5A},
    {'0', 0x30, 0x29}, {'1', 0x31, 0x21}, {'2', 0x32, 0x40}, {'3', 0x33, 0x23},
    {'4', 0x34, 0x24}, {'5', 0x35, 0x25}, {'6', 0x36, 0x5E}, {'7', 0x37, 0x26},
    {'8', 0x38, 0x2A}, {'9', 0x39, 0x28},
    {32, 0x20, 0x20},           // Space
    {39, 0x27, 0x22},           // Apostrophe
    {44, 0x2C, 0x3C},           // Comma
    {45, 0x2D, 0x5F},           // Minus
    {46, 0x2E, 0x3E},           // Period
    {47, 0x2F, 0x3F},           // Slash
    {59, 0x3B, 0x3A},           // Semicolon
    {61, 0x3D, 0x2B},           // Equal
    {91, 0x5B, 0x7B},           // Left bracket
    {92, 0x5C, 0x7C},           // Backslash
    {93, 0x5D, 0x7D},           // Right bracket
    {96, 0x60, 0x7E},           // Grave accent
    {256, 0xFF1B, 0xFF1B},      // Escape
    {257, 0xFF0D, 0xFF0D},      // Enter
    {258, 0xFF09, 0xFF09},      // Tab
    {259, 0xFF08, 0xFF08},      // Backspace
    {260, 0xFF63, 0xFF63},      // Insert
    {261, 0xFFFF, 0xFFFF},      // Delete
    {262, 0xFF53, 0xFF53},      // Right
    {263, 0xFF51, 0xFF51},      // Left
    {264, 0xFF54, 0xFF54},      // Down
    {265, 0xFF52, 0xFF52},      // Up
    {266, 0xFF55, 0xFF55},      // Page up
    {267, 0xFF56, 0xFF56},      // Page down
    {268, 0xFF50, 0xFF50},      // Home
    {269, 0xFF57, 0xFF57},      // End
    {280, 0xFFE5, 0xFFE5},      // Caps lock
    {290, 0xFFBE, 0xFFBE},      // F1
    {291, 0xFFBF, 0xFFBF},      // F2
    {292, 0xFFC0, 0xFFC0},      // F3
    {293, 0xFFC1, 0xFFC1},      // F4
    {294, 0xFFC2, 0xFFC2},      // F5
    {295, 0xFFC3, 0xFFC3},      // F6
    {296, 0xFFC4, 0xFFC4},      // F7
    {297, 0xFFC5, 0xFFC5},      // F8
    {298, 0xFFC6, 0xFFC6},      // F9
    {299, 0xFFC7, 0xFFC7},      // F10
    {300, 0xFFC8, 0xFFC8},      // F11
    {301, 0xFFC9, 0xFFC9},      // F12
    {348, 0xFF9E, 0xFF9E},      // Menu? (unused fallback)
};

} // namespace

uint32_t keyval_from_key(int glfw_key, int mods) {
    for (const KeyEntry& entry : kKeys) {
        if (entry.glfw != glfw_key) continue;
        const bool shift = (mods & kModShift) != 0;
        return shift ? entry.shifted : entry.keyval;
    }
    return 0;
}

uint32_t ibus_state_from_mods(int mods) {
    uint32_t state = 0;
    if (mods & kModShift) state |= kIbusShiftMask;
    if (mods & kModControl) state |= kIbusControlMask;
    if (mods & kModAlt) state |= kIbusMod1Mask;
    if (mods & kModSuper) state |= kIbusSuperMask;
    return state;
}

bool keyval_is_printable(uint32_t keyval) {
    if (keyval == 0) return false;
    if (keyval >= 0x20 && keyval <= 0x7E) return true;
    if (keyval >= 0xA0 && keyval <= 0xFF && keyval != 0x7F) return true;
    // Common X11 Unicode keysym range used by Xkb.
    if (keyval >= 0x01000100u && keyval <= 0x0110FFFFu) return true;
    return false;
}

uint32_t keyval_from_x11_display(void* x11_display, int x11_keycode, int mods) {
    if (!x11_display || x11_keycode <= 0) return 0;
#if defined(__linux__)
    using XkbKeycodeToKeysymFn = unsigned long (*)(void*, unsigned int, int, int);
    static void* handle = [] {
        void* h = dlopen("libX11.so.6", RTLD_NOW | RTLD_GLOBAL);
        if (!h) h = dlopen("libX11.so", RTLD_NOW | RTLD_GLOBAL);
        return h;
    }();
    auto fn = reinterpret_cast<XkbKeycodeToKeysymFn>(
        handle ? dlsym(handle, "XkbKeycodeToKeysym") : nullptr);
    if (!fn) return 0;
    const int level = (mods & kModShift) ? 1 : 0;
    const unsigned long sym = fn(x11_display, unsigned(x11_keycode), 0, level);
    return sym ? uint32_t(sym) : 0;
#else
    (void)mods;
    return 0;
#endif
}

} // namespace bamboo::ime
