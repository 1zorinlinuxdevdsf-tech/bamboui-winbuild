#include <bamboo/components/imagecontainer/ImageContainerLogic.hpp>

#include <algorithm>

namespace bamboo::imagecontainer::logic {

ImageContainerProps resolve(ImageContainerProps props) {
    props.width = std::max(0.0f, props.width);
    props.height = std::max(0.0f, props.height);
    props.radius = std::max(0.0f, props.radius);
    props.radius_tl = std::max(-1.0f, props.radius_tl);
    props.radius_tr = std::max(-1.0f, props.radius_tr);
    props.radius_br = std::max(-1.0f, props.radius_br);
    props.radius_bl = std::max(-1.0f, props.radius_bl);
    props.border_width = std::max(0.0f, props.border_width);
    props.opacity = std::clamp(props.opacity, 0.0f, 1.0f);
    return props;
}

} // namespace bamboo::imagecontainer::logic
