#pragma once

#include <bamboo/component/props.hpp>
#include <bamboo/components/imagecontainer/ImageContainerTypes.hpp>
#include <bamboo/ui/element.hpp>

namespace bamboo::imagecontainer {

// Builds an image surface. Width/height may be left at 0 to preserve the
// source image's natural aspect ratio or native size.
Element build(const ImageContainerProps& props);

Props to_props(const ImageContainerProps& props);

} // namespace bamboo::imagecontainer
