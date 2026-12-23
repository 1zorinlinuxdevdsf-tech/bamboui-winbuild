#include "CanvasSyntax.hpp"
#include "../logic/CanvasLogic.hpp"
namespace bamboo::canvas::syntax {
void apply(Element& element, const CanvasProps& props, const CanvasPreset* preset,
           const std::shared_ptr<Canvas2D>& canvas) {
    const logic::Metrics m = logic::resolve_metrics(props, preset);
    element.w(bamboo::px(m.width)).h(bamboo::px(m.height)).rounded(m.radius).opacity(m.opacity);
    if (canvas) attach(element, canvas);
}
}
