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

#include "CanvasLogic.hpp"
#include <algorithm>
namespace bamboo::canvas::logic {
Metrics resolve_metrics(const CanvasProps& props, const CanvasPreset* preset) {
    const float pw = props.width > 0.0f
                          ? props.width
                          : (preset ? preset->width : kDefaultCanvasWidth);
    const float ph = props.height > 0.0f
                         ? props.height
                         : (preset ? preset->height : kDefaultCanvasHeight);
    const float pr = props.radius >= 0.0f
                         ? props.radius
                         : (preset ? preset->radius : kDefaultCanvasRadius);
    return {std::max(0.0f, pw), std::max(0.0f, ph), std::max(0.0f, pr),
            std::clamp(props.opacity, 0.0f, 1.0f)};
}
}
