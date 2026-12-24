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
// Public command encoding surface for custom passes. A RenderPass is valid
// until end() or until its CommandEncoder dies.

#include <bamboo/gpu/GpuTypes.hpp>
#include <bamboo/gpu/OffscreenTarget.hpp>
#include <bamboo/gpu/Resources.hpp>

#include <cstdint>
#include <memory>
#include <span>

namespace bamboo::gpu {

class CommandEncoder;

class RenderPass {
public:
    RenderPass() = default;
    RenderPass(RenderPass&& other) noexcept;
    RenderPass& operator=(RenderPass&& other) noexcept;
    RenderPass(const RenderPass&) = delete;
    RenderPass& operator=(const RenderPass&) = delete;
    ~RenderPass();

    void set_pipeline(const Pipeline& pipeline);
    void set_bind_group(uint32_t group, const BindGroup& bind_group,
                        std::span<const uint32_t> dynamic_offsets = {});
    void set_vertex_buffer(uint32_t slot, const Buffer& buffer, uint64_t offset = 0);
    void set_index_buffer(const Buffer& buffer, uint64_t offset = 0);
    void set_viewport(float x, float y, float w, float h, float min_depth = 0.0f,
                      float max_depth = 1.0f);
    void set_scissor(uint32_t x, uint32_t y, uint32_t w, uint32_t h);
    void draw(uint32_t vertex_count, uint32_t instance_count = 1,
              uint32_t first_vertex = 0, uint32_t first_instance = 0);
    void draw_indexed(uint32_t index_count, uint32_t instance_count = 1,
                      uint32_t first_index = 0, int32_t base_vertex = 0,
                      uint32_t first_instance = 0);
    void end();
    [[nodiscard]] bool active() const;

private:
    friend class CommandEncoder;
    std::shared_ptr<detail::CommandEncoderHandle> encoder_{};
    std::shared_ptr<detail::RenderPassHandle> handle_{};
};

class CommandEncoder {
public:
    CommandEncoder();
    ~CommandEncoder();
    CommandEncoder(CommandEncoder&&) noexcept;
    CommandEncoder& operator=(CommandEncoder&&) noexcept;
    CommandEncoder(const CommandEncoder&) = delete;
    CommandEncoder& operator=(const CommandEncoder&) = delete;

    RenderPass begin_render_pass(const OffscreenTarget& target, const RenderPassDesc& desc = {});
    void copy_texture(const Texture& src, const Texture& dst, uint32_t width, uint32_t height,
                      uint32_t src_x = 0, uint32_t src_y = 0, uint32_t dst_x = 0,
                      uint32_t dst_y = 0);
    [[nodiscard]] bool valid() const;

private:
    friend class Device;
    friend class RenderPass;
    friend struct detail::Access;
    std::shared_ptr<detail::CommandEncoderHandle> handle_{};
    std::shared_ptr<detail::DeviceState> owner_{};
};

} // namespace bamboo::gpu
