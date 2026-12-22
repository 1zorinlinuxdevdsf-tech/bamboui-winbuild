#include "ShaderSurfaceSyntax.hpp"

#include "../logic/ShaderSurfaceLogic.hpp"

namespace bamboo::shadersurface::syntax {

void apply_size(Element& element, const ShaderSurfaceProps& props) {
    const logic::ResolvedMetrics m = logic::resolve_metrics(props);
    element.w(bamboo::px(m.width)).h(bamboo::px(m.height));
}

void apply_paint(Element& element, const ShaderSurfaceProps& props,
                 const std::shared_ptr<ShaderSurfaceState>& state) {
    const logic::ResolvedMetrics m = logic::resolve_metrics(props);
    element.rounded(m.radius).opacity(m.opacity);
    if (state) attach(element, state);
}

} // namespace bamboo::shadersurface::syntax
