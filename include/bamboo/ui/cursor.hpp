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
#include <initializer_list>

namespace bamboo {

// Pointer cursor shapes a node can ask for. `Auto` lets the host pick from
// what is under the pointer (hand on clickables, I-beam on text and editable
// fields, resize arrows on grips and splitters, the arrow elsewhere).
// `Hidden` hides the pointer while it is over the node.
enum class Cursor : uint8_t {
    Auto = 0,
    Arrow,
    Hand,
    IBeam,
    ResizeH,
    ResizeV,
    ResizeNWSE,
    ResizeNESW,
    Crosshair,
    Hidden,
};

// A set of cursor shapes (bit per Cursor value). Used to disable shapes for a
// subtree: a disabled shape falls back to the arrow, and if the arrow itself
// is disabled the pointer is hidden.
struct CursorSet {
    uint16_t bits = 0;

    constexpr CursorSet() = default;
    constexpr CursorSet(std::initializer_list<Cursor> shapes) {
        for (Cursor c : shapes) bits = uint16_t(bits | bit(c));
    }
    static constexpr CursorSet all() {
        CursorSet s;
        // Every visible shape: Arrow .. Crosshair. (Auto and Hidden are not
        // shapes the host shows, so they never need disabling.)
        for (uint8_t c = uint8_t(Cursor::Arrow); c <= uint8_t(Cursor::Crosshair); ++c) {
            s.bits = uint16_t(s.bits | (1u << c));
        }
        return s;
    }
    [[nodiscard]] constexpr bool has(Cursor c) const { return (bits & bit(c)) != 0; }
    [[nodiscard]] constexpr bool empty() const { return bits == 0; }
    constexpr CursorSet& add(Cursor c) {
        bits = uint16_t(bits | bit(c));
        return *this;
    }
    constexpr CursorSet operator|(CursorSet o) const {
        CursorSet s;
        s.bits = uint16_t(bits | o.bits);
        return s;
    }

private:
    static constexpr uint16_t bit(Cursor c) { return uint16_t(1u << uint8_t(c)); }
};

} // namespace bamboo