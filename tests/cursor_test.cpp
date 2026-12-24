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

// Cursor control without a window: input::resolve_cursor is what the host
// runs over the deepest node under the pointer, after picking a shape itself.

#include <bamboo/bamboo.hpp>

#include "input/input.hpp"

#include <cstdio>

namespace {

int g_failures = 0;

void check(bool ok, const char* what) {
    if (!ok) {
        ++g_failures;
        std::printf("FAIL: %s\n", what);
    }
}

} // namespace

int main() {
    using namespace bamboo;
    using input::resolve_cursor;

    Frame frame;
    frame.begin(400.0f, 300.0f, 1);
    detail::set_frame(&frame);

    // root > panel > row > label
    Element root = div();
    Element panel = div();
    Element row = div();
    Element label = text("hello");
    row.child(label);
    panel.child(row);
    root.child(panel);
    const NodeId leaf = label.id();

    // Nothing set: the host's choice passes through.
    check(resolve_cursor(frame, leaf, Cursor::IBeam) == Cursor::IBeam, "auto keeps the host's shape");
    check(resolve_cursor(frame, leaf, Cursor::Auto) == Cursor::Arrow, "auto with no shape is the arrow");
    check(resolve_cursor(frame, kInvalidNode, Cursor::Hand) == Cursor::Hand, "no node keeps the host's shape");

    // A forced shape on an ancestor covers the subtree.
    panel.cursor(Cursor::Hand);
    check(resolve_cursor(frame, leaf, Cursor::IBeam) == Cursor::Hand, "an ancestor forces its shape");
    // The nearest forcing ancestor wins.
    row.cursor(Cursor::Crosshair);
    check(resolve_cursor(frame, leaf, Cursor::IBeam) == Cursor::Crosshair, "the nearest forced shape wins");
    row.cursor(Cursor::Auto);
    panel.cursor(Cursor::Auto);

    // Disabling the I-beam on text: falls back to the arrow.
    label.disable_cursor(Cursor::IBeam);
    check(resolve_cursor(frame, leaf, Cursor::IBeam) == Cursor::Arrow, "a disabled I-beam falls back to the arrow");
    check(resolve_cursor(frame, leaf, Cursor::Hand) == Cursor::Hand, "other shapes are untouched");

    // Disabled shapes add up down the tree: the hand disabled on an ancestor.
    panel.disable_cursors({Cursor::Hand});
    check(resolve_cursor(frame, leaf, Cursor::Hand) == Cursor::Arrow, "an ancestor's disabled hand applies");
    // A forced shape is still subject to the disabled set.
    row.cursor(Cursor::Hand);
    check(resolve_cursor(frame, leaf, Cursor::IBeam) == Cursor::Arrow, "a forced but disabled shape falls back");
    row.cursor(Cursor::Auto);

    // The arrow disabled too: the pointer hides.
    root.disable_cursor(Cursor::Arrow);
    check(resolve_cursor(frame, leaf, Cursor::IBeam) == Cursor::Hidden, "with the arrow disabled the pointer hides");
    check(resolve_cursor(frame, leaf, Cursor::Auto) == Cursor::Hidden, "auto over a disabled arrow hides");

    // Every shape disabled on a fresh tree.
    Frame frame2;
    frame2.begin(400.0f, 300.0f, 1);
    detail::set_frame(&frame2);
    Element box = div().disable_all_cursors();
    Element inner = div();
    box.child(inner);
    check(resolve_cursor(frame2, inner.id(), Cursor::Hand) == Cursor::Hidden, "disable_all_cursors hides the pointer");
    check(resolve_cursor(frame2, inner.id(), Cursor::ResizeH) == Cursor::Hidden, "even resize arrows");
    // Forcing Hidden directly works without disabling anything.
    Element ghost = div().cursor(Cursor::Hidden);
    check(resolve_cursor(frame2, ghost.id(), Cursor::Hand) == Cursor::Hidden, "Cursor::Hidden hides");

    // CursorSet basics.
    const CursorSet set{Cursor::Hand, Cursor::IBeam};
    check(set.has(Cursor::Hand) && set.has(Cursor::IBeam) && !set.has(Cursor::Arrow), "CursorSet holds its shapes");
    check(CursorSet::all().has(Cursor::Arrow) && CursorSet::all().has(Cursor::Crosshair) &&
              !CursorSet::all().has(Cursor::Hidden),
          "CursorSet::all covers every visible shape");

    detail::set_frame(nullptr);
    if (g_failures == 0) std::printf("all cursor tests passed\n");
    return g_failures == 0 ? 0 : 1;
}