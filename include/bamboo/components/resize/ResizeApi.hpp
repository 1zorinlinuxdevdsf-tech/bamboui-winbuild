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
#include <bamboo/components/resize/ResizeTypes.hpp>
#include <bamboo/ui/element.hpp>

namespace bamboo {
class Ui;
}

namespace bamboo::resize {

// Builds only the split bar. Place it between two flow siblings in a row or
// column; dragging it rebalances those siblings and leaves the bar fixed.
Element build(const ResizeProps& props);
Element build(const ResizeProps& props, Ui& ui);

} // namespace bamboo::resize
