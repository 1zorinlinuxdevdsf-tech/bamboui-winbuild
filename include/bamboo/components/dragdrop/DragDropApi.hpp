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
#include <bamboo/component/props.hpp>
#include <bamboo/components/dragdrop/DragDropTypes.hpp>
#include <bamboo/ui/element.hpp>

#include <functional>

namespace bamboo::dragdrop {

// A transparent box with the drag/drop behavior attached. Add whatever should
// travel with `.child(...)`.
Element build(const DragDropProps& props);

// The same behavior on an element that already exists, which is how any
// component — a button, a card, a whole panel — becomes a source or a target
// without being rebuilt or wrapped.
Element& apply(Element& node, const DragDropProps& props);

// Generic Props form, for the component registry.
Props to_props(const DragDropProps& props);

// Binds the drop callback on an element that already has the target configured
// (by `apply`, `build` or `Element::drop_target`).
Element& on_drop(Element& node, std::function<void(const DropEvent&)> handler);

} // namespace bamboo::dragdrop
