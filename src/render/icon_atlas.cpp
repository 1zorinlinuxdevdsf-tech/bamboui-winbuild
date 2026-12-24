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

#include "icon_atlas.hpp"

#include <bamboo/core/bench.hpp>
#include <bamboo/core/log.hpp>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstring>

#if defined(__GNUC__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
#pragma GCC diagnostic ignored "-Wunused-parameter"
#pragma GCC diagnostic ignored "-Wsign-compare"
#endif
#define NANOSVG_IMPLEMENTATION
#define NANOSVGRAST_IMPLEMENTATION
#include <nanosvg.h>
#include <nanosvgrast.h>
#if defined(__GNUC__)
#pragma GCC diagnostic pop
#endif

namespace bamboo::render {

namespace {
constexpr int kPadding = 1;

uint32_t align_up(uint32_t value, uint32_t alignment) {
    return (value + alignment - 1) & ~(alignment - 1);
}

void replace_all(std::string& text, std::string_view from, std::string_view to) {
    if (from.empty()) return;
    std::size_t at = 0;
    while ((at = text.find(from, at)) != std::string::npos) {
        text.replace(at, from.size(), to);
        at += to.size();
    }
}

// FNV-1a with a caller-chosen basis; two independent bases give a 128-bit key.
uint64_t fnv1a(uint64_t basis, std::string_view text) {
    uint64_t h = basis;
    for (const char c : text) {
        h ^= uint8_t(c);
        h *= 0x100000001B3ull;
    }
    return h;
}
} // namespace

bool IconAtlas::init(wgpu::Device device, wgpu::Queue queue, int size) {
    m_device = device;
    m_queue = queue;
    m_size = size;
    m_x = kPadding;
    m_y = kPadding;
    m_row_h = 0;

    wgpu::TextureDescriptor desc{};
    desc.label = "BamboUI icon atlas";
    desc.usage = wgpu::TextureUsage::TextureBinding | wgpu::TextureUsage::CopyDst;
    desc.dimension = wgpu::TextureDimension::e2D;
    desc.size = {uint32_t(size), uint32_t(size), 1};
    desc.format = wgpu::TextureFormat::RGBA8Unorm;
    desc.mipLevelCount = 1;
    desc.sampleCount = 1;

    m_texture = device.CreateTexture(&desc);
    if (!m_texture) return false;
    ++bench::counters().gpu_textures;
    m_view = m_texture.CreateView();

    wgpu::SamplerDescriptor sampler_desc{};
    sampler_desc.label = "BamboUI icon sampler";
    sampler_desc.addressModeU = wgpu::AddressMode::ClampToEdge;
    sampler_desc.addressModeV = wgpu::AddressMode::ClampToEdge;
    sampler_desc.addressModeW = wgpu::AddressMode::ClampToEdge;
    sampler_desc.magFilter = wgpu::FilterMode::Linear;
    sampler_desc.minFilter = wgpu::FilterMode::Linear;
    sampler_desc.mipmapFilter = wgpu::MipmapFilterMode::Nearest;
    m_sampler = device.CreateSampler(&sampler_desc);

    if (!m_mirror.assign(size_t(m_size) * size_t(m_size) * 4u)) return false;
    m_dirty = false;
    m_cache.reserve(256);
    return bool(m_sampler);
}

bool IconAtlas::allocate(int w, int h, int& out_x, int& out_y) {
    if (w + kPadding * 2 > m_size || h + kPadding * 2 > m_size) return false;

    if (m_x + w + kPadding > m_size) {
        m_x = kPadding;
        m_y += m_row_h + kPadding;
        m_row_h = 0;
    }
    if (m_y + h + kPadding > m_size) return false;

    out_x = m_x;
    out_y = m_y;
    m_x += w + kPadding;
    m_row_h = std::max(m_row_h, h);
    return true;
}

bool IconAtlas::store(Entry& entry, int width, int height, const uint8_t* rgba, int stride) {
    if (width <= 0 || height <= 0 || !rgba) return false;

    int x = 0, y = 0;
    if (!allocate(width, height, x, y)) {
        BAMBOO_WARN("Icon atlas full (%d x %d)", m_size, m_size);
        return false;
    }

    const size_t atlas_stride = size_t(m_size) * 4u;
    const size_t row_pixels = size_t(width) * 4u;
    for (int row = 0; row < height; ++row) {
        uint8_t* dst = m_mirror.data() + size_t(y + row) * atlas_stride + size_t(x) * 4u;
        std::memcpy(dst, rgba + size_t(row) * size_t(stride), row_pixels);
    }
    if (!m_dirty) {
        m_dirty_x0 = x; m_dirty_y0 = y; m_dirty_x1 = x + width; m_dirty_y1 = y + height;
        m_dirty = true;
    } else {
        m_dirty_x0 = std::min(m_dirty_x0, x);
        m_dirty_y0 = std::min(m_dirty_y0, y);
        m_dirty_x1 = std::max(m_dirty_x1, x + width);
        m_dirty_y1 = std::max(m_dirty_y1, y + height);
    }

    const float inv = 1.0f / float(m_size);
    entry.u0 = float(x) * inv;
    entry.v0 = float(y) * inv;
    entry.u1 = float(x + width) * inv;
    entry.v1 = float(y + height) * inv;
    return true;
}

void IconAtlas::release() {
    m_cache.clear();
    m_texture = wgpu::Texture();
    m_view = wgpu::TextureView();
    m_sampler = wgpu::Sampler();
    m_mirror.reset();
    m_dirty = false;
    reset_packer();
}

void IconAtlas::reset_packer() {
    m_x = kPadding;
    m_y = kPadding;
    m_row_h = 0;
}

const IconAtlas::Entry* IconAtlas::ensure(std::string_view svg, float width, float height,
                                          float scale, uint64_t hash_a, uint64_t hash_b) {
    if (svg.empty()) return nullptr;
    if (!m_texture) {
        if (!init(m_device, m_queue, m_size > 0 ? m_size : 2048)) return nullptr;
    }
    if (scale <= 0.0f) scale = 1.0f;

    const int target_w = std::max(1, int(std::lround(std::max(1.0f, width) * scale)));
    const int target_h = std::max(1, int(std::lround(std::max(1.0f, height) * scale)));
    if (hash_a == 0 && hash_b == 0) {
        hash_a = fnv1a(0xCBF29CE484222325ull, svg);
        hash_b = fnv1a(0x27D4EB2F165667C5ull, svg);
    }
    const CacheKey key{hash_a ^ (uint64_t(target_w) << 32) ^ uint64_t(target_h),
                       hash_b ^ (uint64_t(target_h) << 32) ^ uint64_t(target_w)};

    auto cached = m_cache.find(key);
    if (cached != m_cache.end()) return &cached->second;

    std::string source(svg);
    // `currentColor` needs a concrete value for nanosvg. Tinting is applied
    // later by the image shader when the component asks for it.
    replace_all(source, "currentColor", "#ffffff");
    replace_all(source, "currentcolor", "#ffffff");

    NSVGimage* image = nsvgParse(source.data(), "px", 96.0f);
    if (!image || image->width <= 0.0f || image->height <= 0.0f) {
        if (image) nsvgDelete(image);
        return nullptr;
    }

    const float fit =
        std::min(float(target_w) / image->width, float(target_h) / image->height);
    const int out_w = std::max(1, int(std::ceil(image->width * fit)));
    const int out_h = std::max(1, int(std::ceil(image->height * fit)));

    std::vector<uint8_t> rgba(size_t(out_w) * size_t(out_h) * 4u, 0);
    NSVGrasterizer* rasterizer = nsvgCreateRasterizer();
    if (!rasterizer) {
        nsvgDelete(image);
        return nullptr;
    }
    nsvgRasterize(rasterizer, image, 0.0f, 0.0f, fit, rgba.data(), out_w, out_h, out_w * 4);
    nsvgDeleteRasterizer(rasterizer);
    nsvgDelete(image);

    Entry entry;
    entry.w = float(out_w) / scale;
    entry.h = float(out_h) / scale;
    if (!store(entry, out_w, out_h, rgba.data(), out_w * 4)) {
        // Atlas full: drop cached entries and re-pack once. Bounded memory
        // beats unbounded growth; the working set re-rasterizes on demand.
        m_cache.clear();
        reset_packer();
        if (!store(entry, out_w, out_h, rgba.data(), out_w * 4)) return nullptr;
    }

    auto [inserted, _] = m_cache.emplace(key, entry);
    return &inserted->second;
}

void IconAtlas::flush() {
    if (!m_dirty || !m_texture) return;
    if (const char* dump = std::getenv("BAMBOO_ICON_DUMP")) {
        if (FILE* file = std::fopen(dump, "wb")) {
            std::fwrite(m_mirror.data(), 1, m_mirror.size(), file);
            std::fclose(file);
        }
    }
    const int w = m_dirty_x1 - m_dirty_x0;
    const int h = m_dirty_y1 - m_dirty_y0;
    if (w <= 0 || h <= 0) { m_dirty = false; return; }

    const uint32_t row_bytes = align_up(uint32_t(w) * 4u, 256);
    const size_t row_pixels = size_t(w) * 4u;
    const size_t atlas_stride = size_t(m_size) * 4u;
    m_staging.resize(size_t(row_bytes) * size_t(h));
    for (int row = 0; row < h; ++row) {
        const uint8_t* src = m_mirror.data() + size_t(m_dirty_y0 + row) * atlas_stride +
                             size_t(m_dirty_x0) * 4u;
        uint8_t* dst = m_staging.data() + size_t(row) * row_bytes;
        std::memcpy(dst, src, row_pixels);
        if (row_bytes > uint32_t(row_pixels)) {
            std::memset(dst + row_pixels, 0, row_bytes - row_pixels);
        }
    }

    wgpu::TexelCopyTextureInfo dst{};
    dst.texture = m_texture;
    dst.origin = {uint32_t(m_dirty_x0), uint32_t(m_dirty_y0), 0};
    wgpu::TexelCopyBufferLayout layout{};
    layout.bytesPerRow = row_bytes;
    layout.rowsPerImage = uint32_t(h);
    wgpu::Extent3D extent{uint32_t(w), uint32_t(h), 1};

    const auto upload_begin = std::chrono::steady_clock::now();
    m_queue.WriteTexture(&dst, m_staging.data(), m_staging.size(), &layout, &extent);
    bench::counters().upload_ms +=
        std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - upload_begin)
            .count();
    bench::counters().gpu_bytes_uploaded += m_staging.size();
    m_dirty = false;
}

} // namespace bamboo::render
