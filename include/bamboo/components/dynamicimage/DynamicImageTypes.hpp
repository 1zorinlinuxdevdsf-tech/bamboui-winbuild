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

#include <cstdint>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

namespace bamboo::dynamicimage {

enum class Fit {
    Stretch, // fill the exact box, allowing distortion
    Contain, // preserve aspect ratio and letterbox
    Cover,   // preserve aspect ratio and crop to fill
};

enum class PixelFormat {
    RGBA8, // red, green, blue, alpha per pixel
    BGRA8, // blue, green, red, alpha per pixel (X11 frames, most cameras)
};

// One immutable frame handed from a producer thread to the render thread.
// Produced by DynamicTexture update calls and consumed by build().
struct FrameSnapshot {
    std::shared_ptr<const std::vector<uint8_t>> rgba{}; // tightly packed RGBA8
    int width = 0;
    int height = 0;
    uint64_t generation = 0; // 0 = no frame yet; increments on every update

    [[nodiscard]] bool valid() const {
        return rgba && width > 0 && height > 0 &&
               rgba->size() >= size_t(width) * size_t(height) * 4u;
    }
};

// A live, host-owned image source: screen preview, camera, video decoder,
// canvas, game framebuffer, ... The producer thread calls update() with each
// new frame; the UI thread reads snapshot() at build time. Only the latest
// frame is kept (mailbox semantics): producers faster than the display drop
// intermediate frames instead of blocking or queuing unboundedly.
class DynamicTexture {
public:
    DynamicTexture();
    DynamicTexture(const DynamicTexture&) = delete;
    DynamicTexture& operator=(const DynamicTexture&) = delete;

    // Copies one frame into owned RGBA8 storage. stride_bytes is the source
    // row pitch in bytes (0 = tightly packed width*4). BGRA8 input has its
    // red/blue channels swapped during the copy. Returns false on bad input
    // and leaves the previous frame untouched.
    bool update(const uint8_t* data, int width, int height, int stride_bytes = 0,
                PixelFormat format = PixelFormat::RGBA8);
    // Adopts a ready-made RGBA8 buffer without copying it (the buffer must be
    // tightly packed and at least width*height*4 bytes).
    bool update_rgba(std::shared_ptr<const std::vector<uint8_t>> rgba, int width, int height);
    // Drops the current frame (generation still advances, so the renderer
    // stops painting the stale image).
    void clear();

    [[nodiscard]] FrameSnapshot snapshot() const;
    [[nodiscard]] uint64_t generation() const;
    [[nodiscard]] int width() const;
    [[nodiscard]] int height() const;
    bool has_frame() const;

    // Stable cache key of this texture inside the renderer's image cache.
    // Unique per instance, so two textures never share a GPU slot.
    [[nodiscard]] const std::string& key() const { return m_key; }

private:
    struct State {
        mutable std::mutex mutex;
        std::shared_ptr<const std::vector<uint8_t>> rgba{};
        int width = 0;
        int height = 0;
        uint64_t generation = 0;
    };
    std::shared_ptr<State> m_state = std::make_shared<State>();
    std::string m_key;
};

struct DynamicImageProps {
    // Live source. Null (or a texture without frames yet) paints only the
    // background: the registry/Props form has no texture and does the same.
    std::shared_ptr<DynamicTexture> texture{};

    // 0 means derive this axis from the current frame aspect ratio; if both
    // are 0 the frame native pixel size is used (fallback 320x180).
    float width = 0.0f;
    float height = 0.0f;

    Fit fit = Fit::Contain;

    float radius = 0.0f;
    float radius_tl = -1.0f;
    float radius_tr = -1.0f;
    float radius_br = -1.0f;
    float radius_bl = -1.0f;

    bool border = false;
    float border_width = 1.0f;
    std::string border_color{};
    std::string background{};
    float opacity = 1.0f;
};

} // namespace bamboo::dynamicimage
