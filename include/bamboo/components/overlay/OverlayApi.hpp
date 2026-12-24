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
#include <bamboo/components/overlay/OverlayTypes.hpp>
#include <bamboo/ui/element.hpp>

#include <string_view>

namespace bamboo {
class Ui;
}

namespace bamboo::overlay {

// Builds the scrim. Add the panel with `.child(...)`: the overlay centres it,
// paints it after its own background and hit-tests it before the scrim, so the
// panel is always the thing the pointer reaches. Place the result in the tree
// that owns the window (not inside a scrolling card) so the layer covers what
// it should.
Element build(const OverlayProps& props);

// Generic Props form, for the component registry and the overlay path.
Props to_props(const OverlayProps& props);

// ── Modal bookkeeping ──────────────────────────────────────────────────────
// One bool in host state, named by `state_key`. A view that keeps it there
// survives a hot reload, and every write repaints on its own.

[[nodiscard]] bool open(Ui& ui, std::string_view key);
void set_open(Ui& ui, std::string_view key, bool value);
void show(Ui& ui, std::string_view key);
void hide(Ui& ui, std::string_view key);
void toggle(Ui& ui, std::string_view key);

// Closes the modal when the press lands anywhere outside `panel`, which
// includes the scrim behind it. Presses inside the panel are not outside, so a
// blank area of the panel does not dismiss by accident.
void dismiss_on_outside(Element& panel, Ui& ui, std::string_view key);

} // namespace bamboo::overlay
