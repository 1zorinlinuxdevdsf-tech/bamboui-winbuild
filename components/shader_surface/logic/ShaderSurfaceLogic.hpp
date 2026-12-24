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
#include <bamboo/components/shader_surface/ShaderSurfaceApi.hpp>

namespace bamboo::shadersurface::logic {

struct ResolvedMetrics {
    float width = kSurfaceDefaultWidth;
    float height = kSurfaceDefaultHeight;
    float radius = 0.0f;
    float opacity = 1.0f;
};

ResolvedMetrics resolve_metrics(const ShaderSurfaceProps& props);
uint64_t frame_token(const ShaderSurfaceState& state, double now_seconds);

} // namespace bamboo::shadersurface::logic
