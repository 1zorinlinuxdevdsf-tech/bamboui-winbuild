#include <bamboo/components/aurora/AuroraApi.hpp>
#include <bamboo/components/aurora/AuroraLogic.hpp>
#include <bamboo/components/shader_surface/ShaderSurfaceApi.hpp>
namespace bamboo::aurora {
Element build(const AuroraProps& props) {
    return shadersurface::build(logic::to_surface_props(props));
}
}
