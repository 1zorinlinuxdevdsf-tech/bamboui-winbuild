#include <bamboo/components/overlay/OverlayLogic.hpp>

#include <algorithm>

namespace bamboo::overlay::logic {

OverlayProps resolve(OverlayProps props) {
    props.width = std::max(0.0f, props.width);
    props.height = std::max(0.0f, props.height);
    props.padding = std::max(0.0f, props.padding);
    props.gap = std::max(0.0f, props.gap);
    props.opacity = std::clamp(props.opacity, 0.0f, 1.0f);
    props.border_width = std::max(0.0f, props.border_width);

    // A scrim is a whole-window surface: it must never collapse to nothing, and
    // an inset large enough to invert the box is a typo, not a design.
    props.inset = std::clamp(props.inset, -4096.0f, 4096.0f);

    // -1 is the "uniform radius" sentinel for the per-corner values.
    props.radius = std::max(-1.0f, props.radius);
    props.radius_tl = std::max(-1.0f, props.radius_tl);
    props.radius_tr = std::max(-1.0f, props.radius_tr);
    props.radius_br = std::max(-1.0f, props.radius_br);
    props.radius_bl = std::max(-1.0f, props.radius_bl);

    if (props.index < 0) props.index = 0;
    return props;
}

} // namespace bamboo::overlay::logic
