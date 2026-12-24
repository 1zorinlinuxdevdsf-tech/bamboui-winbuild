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
// Reusable offscreen color (+ optional depth) render target. Resizing reuses
// the object; readback is explicit and synchronous.

#include <bamboo/gpu/GpuTypes.hpp>
#include <bamboo/gpu/Resources.hpp>

#include <memory>

namespace bamboo::gpu {

class Device;

class OffscreenTarget {
public:
    OffscreenTarget() = default;

    [[nodiscard]] bool valid() const;
    [[nodiscard]] uint32_t width() const;
    [[nodiscard]] uint32_t height() const;
    [[nodiscard]] TextureFormat format() const;
    [[nodiscard]] bool has_depth() const;
    [[nodiscard]] Texture color_texture() const;
    [[nodiscard]] TextureView color_view() const;
    [[nodiscard]] TextureView depth_view() const;
    explicit operator bool() const { return valid(); }

private:
    friend class Device;
    friend struct detail::Access;
    friend class CommandEncoder;
    std::shared_ptr<detail::OffscreenTargetHandle> handle_{};
    std::shared_ptr<detail::DeviceState> owner_{};
};

} // namespace bamboo::gpu
