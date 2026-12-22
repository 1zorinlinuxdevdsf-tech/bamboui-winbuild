#include "Scene3DLogic.hpp"
#include <algorithm>
namespace bamboo::scene3d::logic {
Metrics resolve_metrics(const Scene3DProps& props) {
    return {std::max(0.0f, props.width), std::max(0.0f, props.height),
            std::max(0.0f, props.radius), std::clamp(props.opacity, 0.0f, 1.0f)};
}
}
