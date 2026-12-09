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
