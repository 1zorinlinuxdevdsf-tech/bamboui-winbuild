#pragma once
#include <bamboo/components/canvas/CanvasApi.hpp>
#include <bamboo/ui/element.hpp>
namespace bamboo::canvas::syntax {
void apply(Element& element, const CanvasProps& props, const CanvasPreset* preset,
           const std::shared_ptr<Canvas2D>& canvas);
}
