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

// Builds a draggable horizontal or vertical slider.
Element build(const SliderProps& props);

// Host-aware form: the thumb glides with the manifest's "state" clip and
// plays the "hover_thumb"/"press_thumb" motion clips. Without Ui it is static.
Element build(const SliderProps& props, Ui& ui);

} // namespace bamboo::slider
