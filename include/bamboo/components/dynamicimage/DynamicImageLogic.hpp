#pragma once

#include <bamboo/components/dynamicimage/DynamicImageTypes.hpp>

namespace bamboo::dynamicimage::logic {

DynamicImageProps resolve(DynamicImageProps props);

// WebGPU requires every uploaded row to start at a 256-byte boundary.
int padded_row_bytes(int width);

// True when the renderer must upload: a new generation, or a size change.
bool needs_upload(uint64_t cached_generation, int cached_width, int cached_height,
                  const FrameSnapshot& frame);

} // namespace bamboo::dynamicimage::logic
