#pragma once

#include <bamboo/components/dynamicimage/DynamicImageTypes.hpp>
#include <bamboo/ui/element.hpp>

namespace bamboo::dynamicimage::syntax {

void apply(Element& el, const DynamicImageProps& props, float width, float height);
bamboo::ImageFit image_fit(Fit fit);

} // namespace bamboo::dynamicimage::syntax
