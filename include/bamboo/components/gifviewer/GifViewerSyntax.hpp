#pragma once

#include <bamboo/components/gifviewer/GifViewerTypes.hpp>
#include <bamboo/ui/element.hpp>

namespace bamboo::gifviewer::syntax {

void apply(Element& el, const GifViewerProps& props, float width, float height);
bamboo::ImageFit image_fit(Fit fit);

} // namespace bamboo::gifviewer::syntax
