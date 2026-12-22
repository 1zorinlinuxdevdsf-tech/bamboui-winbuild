#pragma once
#include <bamboo/components/aurora/AuroraTypes.hpp>
#include <bamboo/components/shader_surface/ShaderSurfaceApi.hpp>
namespace bamboo::aurora::logic {
shadersurface::ShaderSurfaceProps to_surface_props(const AuroraProps& props);
}
