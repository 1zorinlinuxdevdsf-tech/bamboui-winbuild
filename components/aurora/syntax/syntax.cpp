#include <bamboo/components/aurora/AuroraSyntax.hpp>
#include <bamboo/components/aurora/AuroraLogic.hpp>
#include <bamboo/components/shader_surface/ShaderSurfaceApi.hpp>
namespace bamboo::aurora::syntax {
void apply(Element& element, const AuroraProps& props) {
    shadersurface::attach(element, shadersurface::make_state(logic::to_surface_props(props)));
}
}
