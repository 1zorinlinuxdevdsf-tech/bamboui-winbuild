// Copyright 2026 BamboUI Contributors
//
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
//
//     http://www.apache.org/licenses/LICENSE-2.0
//
// Unless required by applicable law or agreed to in writing, software
// distributed under the License is distributed on an "AS IS" BASIS,
// WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
// See the License for the specific language governing permissions and
// limitations under the License.
//
// SPDX-License-Identifier: Apache-2.0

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
