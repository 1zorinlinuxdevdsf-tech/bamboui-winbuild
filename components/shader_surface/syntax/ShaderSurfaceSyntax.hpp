#pragma once
#include <bamboo/components/shader_surface/ShaderSurfaceApi.hpp>
#include <bamboo/ui/element.hpp>

namespace bamboo::shadersurface::syntax {

void apply_size(Element& element, const ShaderSurfaceProps& props);
void apply_paint(Element& element, const ShaderSurfaceProps& props,
                 const std::shared_ptr<ShaderSurfaceState>& state);

} // namespace bamboo::shadersurface::syntax
