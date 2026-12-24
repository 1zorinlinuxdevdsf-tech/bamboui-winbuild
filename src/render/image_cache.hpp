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
#include <future>
#include <memory>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace bamboo::render {

struct ImageData;

struct ImageInfo {
    int width = 0;
    int height = 0;
};

// Natural pixel dimensions, without uploading the image. Returns {0, 0} when
// the file is missing or the format cannot be probed.
ImageInfo image_info(std::string_view path);

// Decodes raster images (PNG, JPEG, GIF, BMP, TGA, PSD, PNM, HDR, PIC via
// stb_image; WebP/TIFF when the optional system libraries are available) and
// keeps native-resolution RGBA8 textures per source path. Animated GIFs keep
// one texture per composited frame.
class ImageCache {
public:
    struct Frame {
        wgpu::Texture texture;
        wgpu::TextureView view;
        uint32_t duration_ms = 0;
    };

    struct Entry {
        std::string path;
        std::vector<Frame> frames;
        int width = 0;
        int height = 0;
        uint64_t last_use = 0;
        uint64_t bytes = 0; // frames * width * height * 4 (RGBA8, no mips)
        uint64_t dynamic_generation = 0; // last generation uploaded by ensure_dynamic

        [[nodiscard]] bool animated() const { return frames.size() > 1; }
    };

    bool init(wgpu::Device device, wgpu::Queue queue, int max_texture_size = 8192);
    // Starts decoding on a worker so independent images overlap. ensure() waits
    // for the decode and only does the GPU upload on the render thread.
    void prefetch(std::string_view path);
    const Entry* ensure(std::string_view path);
    // Persistent-texture variant for host-owned RGBA frames (video/preview):
    // uploads into the existing texture only when generation changes.
    const Entry* ensure_dynamic(std::string_view key, const uint8_t* rgba, int width, int height,
                                uint64_t generation);

    // Animated GIFs advance on a per-path clock. `frame` returns the frame for
    // the supplied monotonic time; `next_frame_time` reports the same clock's
    // next deadline so the host can sleep until the next repaint. Both return
    // null/infinity for still images.
    const Frame* frame(const Entry& entry, double now_seconds);
    double next_frame_time(const Entry& entry, double now_seconds);

    [[nodiscard]] wgpu::Sampler sampler() const { return m_sampler; }

    // Evicts least-recently-used entries until the cached GPU textures fit
    // budget_bytes. Must not run while Entry pointers from ensure() are in
    // use (the renderer calls it before the paint walk and from trim).
    void collect_garbage(uint64_t budget_bytes);

private:
    struct AnimationClock {
        bool started = false;
        size_t index = 0;
        double next_time = 0.0;
    };

    AnimationClock& clock_for(const Entry& entry, double now_seconds);

    wgpu::Device m_device;
    wgpu::Queue m_queue;
    wgpu::Sampler m_sampler;
    int m_max_texture_size = 8192;
    std::unordered_map<std::string, Entry> m_cache;
    std::unordered_map<std::string, std::future<std::shared_ptr<ImageData>>> m_pending;
    std::unordered_map<std::string, bool> m_failed;
    std::unordered_map<std::string, AnimationClock> m_clocks;
    uint64_t m_use_counter = 0;
    uint64_t m_total_bytes = 0;
};

} // namespace bamboo::render
