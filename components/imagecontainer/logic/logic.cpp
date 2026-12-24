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

#include <bamboo/components/imagecontainer/ImageContainerLogic.hpp>

#include <algorithm>

namespace bamboo::imagecontainer::logic {

ImageContainerProps resolve(ImageContainerProps props) {
    props.width = std::max(0.0f, props.width);
    props.height = std::max(0.0f, props.height);
    props.radius = std::max(0.0f, props.radius);
    props.radius_tl = std::max(-1.0f, props.radius_tl);
    props.radius_tr = std::max(-1.0f, props.radius_tr);
    props.radius_br = std::max(-1.0f, props.radius_br);
    props.radius_bl = std::max(-1.0f, props.radius_bl);
    props.border_width = std::max(0.0f, props.border_width);
    props.opacity = std::clamp(props.opacity, 0.0f, 1.0f);
    return props;
}

} // namespace bamboo::imagecontainer::logic
