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

#include <bamboo/components/dragdrop/DragDropLogic.hpp>

#include <algorithm>

namespace bamboo::dragdrop::logic {

namespace {

std::string trimmed(std::string value) {
    const size_t first = value.find_first_not_of(" \t");
    if (first == std::string::npos) return {};
    const size_t last = value.find_last_not_of(" \t");
    return value.substr(first, last - first + 1);
}

} // namespace

DragDropProps resolve(DragDropProps props) {
    props.key = trimmed(props.key);
    props.group = trimmed(props.group);
    props.accepts = trimmed(props.accepts);
    if (props.accepts.empty()) props.accepts = "*";

    if (props.mode != "drag" && props.mode != "drop" && props.mode != "both") {
        props.mode = "both";
    }
    // A source without a key has no identity to hand over: it would only ever
    // match a wildcard, so it stays inert instead of dragging an empty payload.
    if (props.mode != "drop" && props.key.empty()) {
        props.mode = "drop";
    }

    if (props.width < 0.0f) props.width = 0.0f;
    if (props.height < 0.0f) props.height = 0.0f;
    props.padding = std::max(0.0f, props.padding);
    props.gap = std::max(0.0f, props.gap);
    props.border_width = std::max(0.0f, props.border_width);
    if (props.radius < 0.0f) props.radius = 0.0f;
    return props;
}

bool is_source(const DragDropProps& props) {
    return props.enabled && props.mode != "drop" && !props.key.empty();
}

bool is_target(const DragDropProps& props) {
    return props.enabled && props.mode != "drag";
}

} // namespace bamboo::dragdrop::logic
