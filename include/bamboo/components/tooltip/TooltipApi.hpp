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
#include <bamboo/components/tooltip/TooltipTypes.hpp>
#include <bamboo/ui/element.hpp>

namespace bamboo {

class Ui;

} // namespace bamboo

namespace bamboo::tooltip {

// Builds the bubble. Useful when embedding a tooltip in the normal flow.
Element build(const TooltipProps& props);

// Generic Props form, used by the overlay path.
Props to_props(const TooltipProps& props);

// Shows one tooltip above the whole window. (x, y) is the top-left of the
// bubble in logical pixels, so it can be called from any click/signal handler.
void show(Ui& ui, const TooltipProps& props, float x, float y);

// Shows the tooltip while the target is hovered and hides it on leave. The
// default offset places the bubble just below the target.
void attach(Ui& ui, Element target, const TooltipProps& props, float offset_x = 0.0f,
            float offset_y = 8.0f);

// Hides the current overlay, if any.
void hide(Ui& ui);

} // namespace bamboo::tooltip
