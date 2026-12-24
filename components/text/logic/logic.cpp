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

#include "TextLogic.hpp"

#include <algorithm>

namespace bamboo::txt::logic {

ResolvedTextStyle resolve(const Style& style, float inherited_size) {
    ResolvedTextStyle resolved;
    resolved.size = style.font_size > 0.0f ? style.font_size : inherited_size;
    if (resolved.size <= 0.0f) resolved.size = 15.0f;
    resolved.line_height = effective_line_height(resolved.size, style.line_height);
    return resolved;
}

float effective_line_height(float size, float multiplier) {
    const float factor = multiplier > 0.0f ? multiplier : 1.35f;
    return std::max(size, size * factor);
}

int effective_line_clamp(const Style& style) {
    return std::max(0, style.line_clamp);
}

} // namespace bamboo::txt::logic
