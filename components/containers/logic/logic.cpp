#include <bamboo/components/containers/ContainersLogic.hpp>

#include <algorithm>

namespace bamboo::containers::logic {

ContainersProps resolve(ContainersProps props) {
    props.width = std::max(0.0f, props.width);
    props.height = std::max(0.0f, props.height);
    props.padding = std::max(0.0f, props.padding);
    props.gap = std::max(0.0f, props.gap);
    props.border_width = std::max(0.0f, props.border_width);
    props.radius = std::max(0.0f, props.radius);

    // -1 is the "use radius" sentinel; values below it are invalid.
    props.radius_tl = std::max(-1.0f, props.radius_tl);
    props.radius_tr = std::max(-1.0f, props.radius_tr);
    props.radius_br = std::max(-1.0f, props.radius_br);
    props.radius_bl = std::max(-1.0f, props.radius_bl);
    return props;
}

} // namespace bamboo::containers::logic
