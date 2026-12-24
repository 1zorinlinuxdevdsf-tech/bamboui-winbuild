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
#include <string_view>

namespace bamboo::devtools {

// Element and layout inspector.
//
// The devtools is its own window, built with BamboUI, that runs as a separate
// process born from this one. `open()` starts it, this app keeps laying out as
// usual, and every frame the inspector receives is the tree the engine really
// resolved: ids, rectangles, direction, padding, gap, text and shape kind.
// Console lines published through BAMBOO_* reach the same window.
//
// Nothing here is device- or window-specific, and the app does not need to know
// how the data travels: the core calls `publish()` after layout when the
// inspector is open.

// Starts the inspector (idempotent). The window is spawned next to the app's
// own executable, or wherever BAMBOO_DEVTOOLS_BIN points.
bool open();

// Stops publishing and closes the inspector window.
void close();

// True while the inspector is open.
[[nodiscard]] bool attached();

// True once after the inspector window went away on its own (its close
// button). The inspector cannot report that over a closed socket, so the core
// asks this each frame and closes the session with it: picking off, selection
// dropped and the highlight gone, exactly as if the host had called close().
[[nodiscard]] bool window_closed();

// Loopback port the inspector is listening on, or 0 when it is closed. Exposed
// so a host can log it or drive the transport itself.
[[nodiscard]] int port();

// Opens if closed, closes if open. Returns the new state. Bound to F12.
[[nodiscard]] bool toggle();

// ── picking ──────────────────────────────────────────────────────────────────
// The gesture a browser inspector has: while the picker is armed, moving the
// pointer over the app outlines the element underneath, a click selects it and
// Esc leaves the mode. The outline is core chrome: it paints above the app and
// never takes input from it.
[[nodiscard]] bool picking();
void set_picking(bool on);

// The element selected by the picker, or kInvalidNode. Selection survives
// rebuilds and is mirrored in the inspector window.
[[nodiscard]] NodeId selected();
void select(NodeId id);

// ── layout overlay ──────────────────────────────────────────────────────────
// Optional diagnostic overlay painted as core chrome in the app: one outline
// per laid-out box (theme primary) and a danger-coloured outline + label for
// children whose rect exceeds their parent's rect. Off by default. Toggle via
// this API, the inspector's command (protocol "overlay\tmode=1/0") or
// BAMBOO_DEVTOOLS_LAYOUT_OVERLAY=1 at open().
[[nodiscard]] bool layout_overlay();
void set_layout_overlay(bool on);

// True when the app was started with BAMBOO_DEVTOOLS=1. App::run uses it to
// open the inspector on startup, so a run configuration can ask for it without
// touching app code.
[[nodiscard]] bool enabled();

// Hands one laid-out frame to the inspector, together with what the picker is
// over and has selected. Cheap and a no-op when closed; called by the core.
// `title` is the window title the app asked for.
void publish(const Frame& frame, std::string_view title, float scale);

} // namespace bamboo::devtools
