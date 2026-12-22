#include "CanvasLogic.hpp"
#include <algorithm>
namespace bamboo::canvas::logic {
Metrics resolve_metrics(const CanvasProps& props, const CanvasPreset* preset) {
    const float pw = props.width > 0.0f ? props.width : (preset ? preset->width : 320.0f);
    const float ph = props.height > 0.0f ? props.height : (preset ? preset->height : 180.0f);
    const float pr = props.radius >= 0.0f ? props.radius : (preset ? preset->radius : 0.0f);
    return {std::max(0.0f, pw), std::max(0.0f, ph), std::max(0.0f, pr),
            std::clamp(props.opacity, 0.0f, 1.0f)};
}
}
