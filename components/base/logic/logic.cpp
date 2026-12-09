#include "BaseLogic.hpp"

#include <algorithm>

namespace bamboo::base::logic {

BaseProps resolve(BaseProps props) {
    props.padding = std::max(0.0f, props.padding);
    props.gap = std::max(0.0f, props.gap);
    return props;
}

} // namespace bamboo::base::logic
