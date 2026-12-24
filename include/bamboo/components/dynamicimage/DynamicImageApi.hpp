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
