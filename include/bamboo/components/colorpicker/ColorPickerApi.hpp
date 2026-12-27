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
#include <bamboo/components/colorpicker/ColorPickerTypes.hpp>
#include <bamboo/ui/element.hpp>

namespace bamboo {
class Ui;
}

namespace bamboo::colorpicker {

/// Builds the colour-picker UI. The returned Element is a self-contained,
/// theme-driven control: optional preview strip, saturation/value gradient
/// field, hue ramp, optional alpha slider, editable hex input with a real
/// copy-to-clipboard button and customizable preset swatches. Every part and
/// colour can be toggled/styled through ColorPickerProps/Style. State is
/// host-owned via state_key; this component only reads/writes ui.state().
Element build(Ui& ui, const ColorPickerProps& props);

} // namespace bamboo::colorpicker