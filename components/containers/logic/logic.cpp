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

#include <bamboo/components/containers/ContainersLogic.hpp>

#include <algorithm>

namespace bamboo::containers::logic {

ContainersProps resolve(ContainersProps props) {
    props.width = std::max(0.0f, props.width);
    props.height = std::max(0.0f, props.height);
    props.padding = std::max(0.0f, props.padding);
    props.gap = std::max(0.0f, props.gap);
    props.border_width = std::max(0.0f, props.border_width);
    props.radius = std::max(0.0f, props.radius);

    // -1 is the "use radius" sentinel; values below it are invalid.
    props.radius_tl = std::max(-1.0f, props.radius_tl);
    props.radius_tr = std::max(-1.0f, props.radius_tr);
    props.radius_br = std::max(-1.0f, props.radius_br);
    props.radius_bl = std::max(-1.0f, props.radius_bl);
    return props;
}

} // namespace bamboo::containers::logic
