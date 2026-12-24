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
#include <dawn/webgpu_cpp.h>
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

#include "mirror_buffer.hpp"

namespace bamboo::render {

// RGBA atlas for SVG icons. Icons keep their original colors; an optional tint
// is applied at draw time by the image shader.
class IconAtlas {
public:
    struct Entry {
        float u0 = 0.0f, v0 = 0.0f, u1 = 0.0f, v1 = 0.0f;
        float w = 0.0f, h = 0.0f; // logical px
    };

    bool init(wgpu::Device device, wgpu::Queue queue, int size = 2048);

    // `hash_a`/`hash_b` are the SVG's two FNV-1a hashes when the caller
    // already knows them (a node computes them once when its icon is set);
    // zero means "hash the string here".
    const Entry* ensure(std::string_view svg, float width, float height, float scale,
                        uint64_t hash_a = 0, uint64_t hash_b = 0);

    // One batched upload for all icons discovered during a frame.
    void flush();

    // Drops the texture, mirror and cache (memory trim on hide/iconify).
    // ensure() recreates everything lazily on next use.
    void release();

    [[nodiscard]] wgpu::TextureView view() const { return m_view; }
    [[nodiscard]] wgpu::Sampler sampler() const { return m_sampler; }

private:
    // Two independent 64-bit hashes of the SVG source mixed with the target
    // size. The old key embedded the whole SVG text, which kept a full copy of
    // every rendered icon on the heap; 128 bits makes collisions negligible
    // without storing the source.
    struct CacheKey {
        uint64_t a = 0;
        uint64_t b = 0;

        bool operator==(const CacheKey& other) const { return a == other.a && b == other.b; }
    };

    struct CacheKeyHash {
        size_t operator()(const CacheKey& k) const {
            return size_t(k.a ^ (k.b * 0x9E3779B97F4A7C15ull));
        }
    };

    bool allocate(int w, int h, int& out_x, int& out_y);
    bool store(Entry& entry, int width, int height, const uint8_t* rgba, int stride);
    void reset_packer();

    wgpu::Device m_device;
    wgpu::Queue m_queue;
    wgpu::Texture m_texture;
    wgpu::TextureView m_view;
    wgpu::Sampler m_sampler;

    int m_size = 0;
    int m_x = 1;
    int m_y = 1;
    int m_row_h = 0;
    // CPU mirror + dirty rectangle for batched uploads.
    MirrorBuffer m_mirror;
    int m_dirty_x0 = 0, m_dirty_y0 = 0, m_dirty_x1 = 0, m_dirty_y1 = 0;
    bool m_dirty = false;
    std::vector<uint8_t> m_staging;
    std::unordered_map<CacheKey, Entry, CacheKeyHash> m_cache;
};

} // namespace bamboo::render
