#include "MultilineInputLogic.hpp"

#include <algorithm>

namespace bamboo::multilineinput::logic {

MultilineInputProps resolve(MultilineInputProps props) {
    props.size = std::clamp(props.size, 1.0f, 512.0f);
    props.width = std::max(0.0f, props.width);
    props.height = std::max(0.0f, props.height);
    props.min_width = std::max(0.0f, props.min_width);
    props.min_height = std::max(0.0f, props.min_height);
    props.padding_x = std::max(0.0f, props.padding_x);
    props.border = std::max(0.0f, props.border);
    // -1 means "use the legacy border value"; anything below it is invalid.
    props.border_width = std::max(-1.0f, props.border_width);
    // -1 is the "use the theme radius" sentinel; anything below it is invalid.
    if (props.radius < -1.0f) props.radius = -1.0f;
    return props;
}

} // namespace bamboo::multilineinput::logic
