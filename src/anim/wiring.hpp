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
#include <bamboo/anim/Motion.hpp>

namespace bamboo {

struct Manifest;
class Props;

namespace anim {

// Applies the generic roles of a component manifest (hover, hover_transition,
// press, click, toggle, loop, enter) to the component root right after its
// builder returns. Component-specific roles (state, caret, menu_drop, ...) are
// ignored here and consumed by the component code itself via
// ComponentRegistry::animation().
void wire_component_animations(Ui& ui, const Manifest& manifest, Element& root,
                               const Props& props);

} // namespace anim
} // namespace bamboo
