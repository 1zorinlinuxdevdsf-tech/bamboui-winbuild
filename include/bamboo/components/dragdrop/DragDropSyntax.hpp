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
#include <bamboo/components/dragdrop/DragDropTypes.hpp>
#include <bamboo/ui/element.hpp>

#include <string_view>

namespace bamboo::dragdrop::syntax {

// Applies the box (padding, paint, radius) and the drag/drop flags.
void apply(Element& el, const DragDropProps& props);

// Only the flags: no box, no paint. This is what decorates an existing
// component without touching the layout its author chose.
void attach(Element& el, const DragDropProps& props);

// Theme tokens plus #rgb/#rgba/#rrggbb/#rrggbbaa, shared with the layout
// strings of the manifest.
Color parse_color(std::string_view text, Color fallback);

} // namespace bamboo::dragdrop::syntax
