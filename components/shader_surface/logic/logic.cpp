#include "ShaderSurfaceLogic.hpp"

#include <algorithm>
#include <cmath>

namespace bamboo::shadersurface::logic {

ResolvedMetrics resolve_metrics(const ShaderSurfaceProps& props) {
    ResolvedMetrics out;
    out.width = std::max(0.0f, props.width);
    out.height = std::max(0.0f, props.height);
    out.radius = std::max(0.0f, props.radius);
    out.opacity = std::clamp(props.opacity, 0.0f, 1.0f);
    return out;
}

uint64_t frame_token(const ShaderSurfaceState& state, double now_seconds) {
    if (!state.animated() || state.paint_hz() <= 0.0f) return 0;
    return uint64_t(std::floor(std::max(0.0, now_seconds) * double(state.paint_hz())));
}

} // namespace bamboo::shadersurface::logic
