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

namespace bamboo::dragdrop::logic {

// Normalizes mode/key/group: trims the strings, drops an empty key and turns an
// unknown mode into "both".
DragDropProps resolve(DragDropProps props);

// True when the resolved props make the box a draggable item.
bool is_source(const DragDropProps& props);
// True when the resolved props make the box a drop target.
bool is_target(const DragDropProps& props);

} // namespace bamboo::dragdrop::logic
