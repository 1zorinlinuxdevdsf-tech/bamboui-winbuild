#pragma once
#include <bamboo/components/scene3d/Scene3DApi.hpp>
#include <bamboo/ui/element.hpp>
namespace bamboo::scene3d::syntax {
void apply(Element& element, const Scene3DProps& props,
           const std::shared_ptr<Scene3DState>& state);
}
