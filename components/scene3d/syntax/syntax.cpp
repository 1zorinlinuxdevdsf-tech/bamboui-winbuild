#include "Scene3DSyntax.hpp"
#include "../logic/Scene3DLogic.hpp"
namespace bamboo::scene3d::syntax {
void apply(Element& element, const Scene3DProps& props,
           const std::shared_ptr<Scene3DState>& state) {
    const logic::Metrics m = logic::resolve_metrics(props);
    element.w(bamboo::px(m.width)).h(bamboo::px(m.height)).rounded(m.radius).opacity(m.opacity);
    if (state) attach(element, state);
}
}
