#include <bamboo/components/tooltip/TooltipLogic.hpp>

#include <algorithm>

namespace bamboo::tooltip::logic {

TooltipProps resolve(TooltipProps props) {
    props.size = std::clamp(props.size, 1.0f, 512.0f);
    props.width = std::max(0.0f, props.width);
    props.height = std::max(0.0f, props.height);
    props.padding_x = std::max(0.0f, props.padding_x);
    props.padding_y = std::max(0.0f, props.padding_y);
    props.border_width = std::max(0.0f, props.border_width);
    props.delay = std::clamp(props.delay, 0.0f, 60.0f);

    if (props.compact) {
        props.size = std::min(props.size, 11.5f);
        props.padding_x = std::min(props.padding_x, 7.0f);
        props.padding_y = std::min(props.padding_y, 3.5f);
        props.border_width = std::min(props.border_width, 1.0f);
    }

    // -1 is the theme/fallback sentinel for the uniform radius and the
    // "inherit radius" sentinel for each corner.
    props.radius = std::max(-1.0f, props.radius);
    props.radius_tl = std::max(-1.0f, props.radius_tl);
    props.radius_tr = std::max(-1.0f, props.radius_tr);
    props.radius_br = std::max(-1.0f, props.radius_br);
    props.radius_bl = std::max(-1.0f, props.radius_bl);
    return props;
}

} // namespace bamboo::tooltip::logic
