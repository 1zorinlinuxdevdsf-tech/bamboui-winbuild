#include <bamboo/components/icon/IconLogic.hpp>

namespace bamboo::icon::logic {

IconProps resolve(IconProps props) {
    if (props.size <= 0.0f) props.size = 20.0f;
    return props;
}

} // namespace bamboo::icon::logic
