#pragma once
#include <bamboo/components/shader_surface/ShaderSurfaceApi.hpp>

namespace bamboo::shadersurface::logic {

struct ResolvedMetrics {
    float width = kSurfaceDefaultWidth;
    float height = kSurfaceDefaultHeight;
    float radius = 0.0f;
    float opacity = 1.0f;
};

ResolvedMetrics resolve_metrics(const ShaderSurfaceProps& props);
uint64_t frame_token(const ShaderSurfaceState& state, double now_seconds);

} // namespace bamboo::shadersurface::logic
