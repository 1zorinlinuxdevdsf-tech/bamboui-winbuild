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

#include <bamboo/components/dynamicimage/DynamicImageLogic.hpp>

#include <algorithm>
#include <atomic>
#include <cstring>
#include <utility>

namespace bamboo::dynamicimage {

DynamicTexture::DynamicTexture() {
    static std::atomic<uint64_t> next_id{1};
    m_key = "dynamicimage/" + std::to_string(next_id.fetch_add(1));
}

bool DynamicTexture::update(const uint8_t* data, int width, int height, int stride_bytes,
                            PixelFormat format) {
    if (!data || width <= 0 || height <= 0) return false;
    const int src_stride = stride_bytes > 0 ? stride_bytes : width * 4;
    if (src_stride < width * 4) return false;
    auto rgba = std::make_shared<std::vector<uint8_t>>(size_t(width) * size_t(height) * 4u);
    uint8_t* dst = rgba->data();
    if (format == PixelFormat::BGRA8) {
        for (int y = 0; y < height; ++y) {
            const uint8_t* src = data + size_t(y) * size_t(src_stride);
            uint8_t* row = dst + size_t(y) * size_t(width) * 4u;
            for (int x = 0; x < width; ++x) {
                row[x * 4 + 0] = src[x * 4 + 2];
                row[x * 4 + 1] = src[x * 4 + 1];
                row[x * 4 + 2] = src[x * 4 + 0];
                row[x * 4 + 3] = src[x * 4 + 3];
            }
        }
    } else {
        for (int y = 0; y < height; ++y) {
            std::memcpy(dst + size_t(y) * size_t(width) * 4u,
                        data + size_t(y) * size_t(src_stride), size_t(width) * 4u);
        }
    }
    std::lock_guard<std::mutex> lock(m_state->mutex);
    m_state->rgba = std::move(rgba);
    m_state->width = width;
    m_state->height = height;
    ++m_state->generation;
    return true;
}

bool DynamicTexture::update_rgba(std::shared_ptr<const std::vector<uint8_t>> rgba, int width,
                                 int height) {
    if (!rgba || width <= 0 || height <= 0 ||
        rgba->size() < size_t(width) * size_t(height) * 4u) {
        return false;
    }
    std::lock_guard<std::mutex> lock(m_state->mutex);
    m_state->rgba = std::move(rgba);
    m_state->width = width;
    m_state->height = height;
    ++m_state->generation;
    return true;
}

void DynamicTexture::clear() {
    std::lock_guard<std::mutex> lock(m_state->mutex);
    m_state->rgba.reset();
    m_state->width = 0;
    m_state->height = 0;
    ++m_state->generation;
}

FrameSnapshot DynamicTexture::snapshot() const {
    std::lock_guard<std::mutex> lock(m_state->mutex);
    FrameSnapshot frame;
    frame.rgba = m_state->rgba;
    frame.width = m_state->width;
    frame.height = m_state->height;
    frame.generation = m_state->generation;
    return frame;
}

uint64_t DynamicTexture::generation() const {
    std::lock_guard<std::mutex> lock(m_state->mutex);
    return m_state->generation;
}

int DynamicTexture::width() const {
    std::lock_guard<std::mutex> lock(m_state->mutex);
    return m_state->width;
}

int DynamicTexture::height() const {
    std::lock_guard<std::mutex> lock(m_state->mutex);
    return m_state->height;
}

bool DynamicTexture::has_frame() const { return snapshot().valid(); }

namespace logic {

DynamicImageProps resolve(DynamicImageProps props) {
    props.width = std::max(0.0f, props.width);
    props.height = std::max(0.0f, props.height);
    props.radius = std::max(0.0f, props.radius);
    props.radius_tl = std::max(-1.0f, props.radius_tl);
    props.radius_tr = std::max(-1.0f, props.radius_tr);
    props.radius_br = std::max(-1.0f, props.radius_br);
    props.radius_bl = std::max(-1.0f, props.radius_bl);
    props.border_width = std::max(0.0f, props.border_width);
    props.opacity = std::clamp(props.opacity, 0.0f, 1.0f);
    return props;
}

int padded_row_bytes(int width) {
    if (width <= 0) return 0;
    const int bytes = width * 4;
    return ((bytes + 255) / 256) * 256;
}

bool needs_upload(uint64_t cached_generation, int cached_width, int cached_height,
                  const FrameSnapshot& frame) {
    if (!frame.valid()) return false;
    return cached_generation != frame.generation || cached_width != frame.width ||
           cached_height != frame.height;
}

} // namespace logic

} // namespace bamboo::dynamicimage
