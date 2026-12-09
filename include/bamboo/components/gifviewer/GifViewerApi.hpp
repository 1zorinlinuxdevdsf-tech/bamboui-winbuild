#pragma once

#include <bamboo/component/props.hpp>
#include <bamboo/components/gifviewer/GifViewerTypes.hpp>
#include <bamboo/ui/element.hpp>

namespace bamboo::gifviewer {

// Builds an animated GIF surface. Width/height may be left at 0 to preserve
// the source's natural aspect ratio or native size.
Element build(const GifViewerProps& props);

Props to_props(const GifViewerProps& props);

} // namespace bamboo::gifviewer
