#include <bamboo/components/button/ButtonLogic.hpp>

#include <algorithm>

namespace bamboo::button::logic {

ButtonProps resolve(ButtonProps props) {
    props.size = std::clamp(props.size, 1.0f, 512.0f);
    props.width = std::max(0.0f, props.width);
    props.height = std::max(0.0f, props.height);
    props.padding_x = std::max(0.0f, props.padding_x);
    const auto side = [](float value) { return value < 0.0f ? -1.0f : value; };
    props.padding_left = side(props.padding_left);
    props.padding_right = side(props.padding_right);
    props.border_width = std::max(0.0f, props.border_width);
    if (props.radius < -1.0f) props.radius = -1.0f;
    return props;
}

} // namespace bamboo::button::logic
