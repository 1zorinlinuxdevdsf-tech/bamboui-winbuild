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

#include "ShaderSurfaceLogic.hpp"

#include <algorithm>
#include <cmath>

namespace bamboo::shadersurface::logic {

ResolvedMetrics resolve_metrics(const ShaderSurfaceProps& props) {
    ResolvedMetrics out;
    out.width = std::max(0.0f, props.width);
    out.height = std::max(0.0f, props.height);
    out.radius = std::max(0.0f, props.radius);
    out.opacity = std::clamp(props.opacity, 0.0f, 1.0f);
    return out;
}

uint64_t frame_token(const ShaderSurfaceState& state, double now_seconds) {
    if (!state.animated() || state.paint_hz() <= 0.0f) return 0;
    return uint64_t(std::floor(std::max(0.0, now_seconds) * double(state.paint_hz())));
}

} // namespace bamboo::shadersurface::logic
