#pragma once

#include <bamboo/components/imagecontainer/ImageContainerTypes.hpp>
#include <bamboo/ui/element.hpp>

namespace bamboo::imagecontainer::syntax {

void apply(Element& el, const ImageContainerProps& props, float width, float height);
bamboo::ImageFit image_fit(Fit fit);

} // namespace bamboo::imagecontainer::syntax
