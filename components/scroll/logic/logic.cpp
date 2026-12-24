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

#include <bamboo/components/scroll/ScrollLogic.hpp>

#include <algorithm>

namespace bamboo::scroll::logic {

ScrollProps resolve(ScrollProps props) {
    props.width = std::max(1.0f, props.width);
    props.hover_width = std::max(props.width, props.hover_width);
    props.inset = std::max(0.0f, props.inset);
    props.min_thumb = std::max(1.0f, props.min_thumb);
    props.viewport_width = std::max(0.0f, props.viewport_width);
    props.viewport_height = std::max(0.0f, props.viewport_height);
    props.padding = std::max(0.0f, props.padding);
    props.gap = std::max(0.0f, props.gap);
    return props;
}

} // namespace bamboo::scroll::logic
