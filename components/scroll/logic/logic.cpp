#include <bamboo/components/scroll/ScrollLogic.hpp>

#include <algorithm>

namespace bamboo::scroll::logic {

ScrollProps resolve(ScrollProps props) {
    props.width = std::max(1.0f, props.width);
    props.hover_width = std::max(props.width, props.hover_width);
    props.inset = std::max(0.0f, props.inset);
    props.min_thumb = std::max(1.0f, props.min_thumb);
    props.viewport_width = std::max(0.0f, props.viewport_width);
    props.viewport_height = std::max(0.0f, props.viewport_height);
    props.padding = std::max(0.0f, props.padding);
    props.gap = std::max(0.0f, props.gap);
    return props;
}

} // namespace bamboo::scroll::logic
