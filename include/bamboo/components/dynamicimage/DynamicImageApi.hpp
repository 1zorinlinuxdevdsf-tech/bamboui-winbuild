#pragma once

#include <bamboo/component/props.hpp>
#include <bamboo/components/dynamicimage/DynamicImageTypes.hpp>
#include <bamboo/ui/element.hpp>

namespace bamboo::dynamicimage {

// Builds a live-image surface from a DynamicTexture. The texture is sampled
// at build time: call request_repaint() (or a 1/60 timer) when its generation
// advances to present new frames.
Element build(const DynamicImageProps& props);

Props to_props(const DynamicImageProps& props);

} // namespace bamboo::dynamicimage
