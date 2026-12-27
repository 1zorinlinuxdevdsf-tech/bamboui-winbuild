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
#include <bamboo/components/slider/SliderTypes.hpp>
#include <bamboo/ui/element.hpp>

namespace bamboo {
class Ui;
}

namespace bamboo::slider {

/// Builds a native BamboUI slider (single value or two-thumb range). The
/// returned Element is the actual root node, so fluent Element styling can be
/// chained on it; per-part styling lives in SliderProps::style. Without Ui the
/// slider is self-contained and still draggable/keyboard-operable; with Ui it
/// persists values in Ui::state() under state_key, wires focus/pointer state
/// and plays the manifest state/hover/press motion clips.
Element build(const SliderProps& props);

// Host-aware form: the thumb glides with the manifest's "state" clip and
// plays the "hover_thumb"/"press_thumb" motion clips. Values persist in
// Ui::state() under state_key. Without Ui it is static-state but draggable.
Element build(const SliderProps& props, Ui& ui);

} // namespace bamboo::slider
