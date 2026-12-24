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
#include <bamboo/components/shapes/ShapesTypes.hpp>
#include <bamboo/ui/element.hpp>

namespace bamboo::shapes {

// Returns a normal Element, so callers can chain layout helpers on top. The
// node paints itself through Element::shape, which the core renderer knows how
// to draw without extra geometry.
Element build(const ShapesProps& props);

} // namespace bamboo::shapes
