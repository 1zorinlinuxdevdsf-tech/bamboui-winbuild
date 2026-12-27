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
// Shared texture/fence device features that Dawn vendors in this build expose
// behind WGPUFeatureName and only enable when the adapter reports support.
// The same helper is used by every device creation site (windowed context,
// public headless Device, legacy offscreen Offscreen) so behaviour matches.

#include <dawn/webgpu_cpp.h>

#include <vector>

namespace bamboo::gpu::dawn_features {

inline void append_supported_shared_features(const wgpu::Adapter& adapter,
                                              std::vector<wgpu::FeatureName>& out) {
    if (!adapter) return;
    const wgpu::FeatureName candidates[] = {
        wgpu::FeatureName::SharedTextureMemoryDmaBuf,
        wgpu::FeatureName::SharedTextureMemoryEGLImage,
        wgpu::FeatureName::SharedFenceSyncFD,
        wgpu::FeatureName::SharedFenceEGLSync,
        wgpu::FeatureName::SharedTextureMemoryDXGISharedHandle,
        wgpu::FeatureName::SharedFenceDXGISharedHandle,
        wgpu::FeatureName::SharedTextureMemoryD3D11Texture2D,
        wgpu::FeatureName::SharedTextureMemoryIOSurface,
        wgpu::FeatureName::SharedFenceMTLSharedEvent,
    };
    for (const wgpu::FeatureName feature : candidates) {
        if (static_cast<bool>(adapter.HasFeature(feature))) out.push_back(feature);
    }
}

} // namespace bamboo::gpu::dawn_features
