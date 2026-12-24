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
// Public instanced drawing with analytic anti-aliasing (SDF + fwidth).
//
// Two layers, both built on the same WGSL contract (shaders/instanced_shapes.wgsl):
//   - AaInstanceList: CPU-only, device-free batch builder that encodes
//     instances into the 240-byte AaGpuInstance layout shared with the shader.
//     The renderer's Canvas2D batch uses it directly.
//   - InstancedShapes: GPU batch on bamboUI::gpu::Device; owns the storage
//     buffer, cached pipeline/bind groups and writes/draws instances through a
//     public RenderPass. No per-frame allocations once capacity is reserved.
//
// Analytic coverage contract:
//   d = signed distance to the shape (negative inside, same units as geometry)
//   fw = max(fwidth(d), 1e-5)             // physical pixel footprint
//   ramp = max(fw * aa_width, 1e-5) + 2 * softness
//   coverage = clamp(0.5 - d / ramp, 0, 1)
// aa_width > 1 widens/softens the edge, < 1 sharpens it; softness adds an
// outward/inward falloff in geometry units (logical pixels in Canvas2D, so
// fwidth already accounts for DPR). Output is premultiplied RGBA and blends
// with BlendMode::Premultiplied (One / OneMinusSrcAlpha).

#include <bamboo/gpu/CommandEncoder.hpp>
#include <bamboo/gpu/Descriptors.hpp>
#include <bamboo/gpu/Device.hpp>
#include <bamboo/gpu/PipelineCache.hpp>
#include <bamboo/gpu/Resources.hpp>

#include <array>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace bamboo::gpu {

inline constexpr uint32_t kAaMaxPolygonPoints = 8;
inline constexpr uint32_t kAaMaxInstances = 262144;
inline constexpr uint32_t kAaInvalidIndex = 0xFFFFFFFFu;
inline constexpr uint32_t kAaInstanceFloats = 60; // 15 vec4 (see AaGpuInstance)
inline constexpr uint64_t kAaInstanceBytes = uint64_t(kAaInstanceFloats) * sizeof(float);
inline constexpr float kAaDefaultWidth = 1.0f;
inline constexpr float kAaMinAaWidth = 0.05f;

enum class AaShapeKind : uint32_t {
    RoundedRect = 0,
    Ellipse = 1,
    Capsule = 2,
    Arc = 3,
    Polygon = 4,
    Triangle = 5,
};

enum class AaGradient : uint32_t { None = 0, Linear = 1, Radial = 2 };

struct AaColor {
    float r = 1.0f;
    float g = 1.0f;
    float b = 1.0f;
    float a = 1.0f;

    [[nodiscard]] static constexpr AaColor rgba(float rr, float gg, float bb, float aa = 1.0f) {
        return AaColor{rr, gg, bb, aa};
    }
};

struct AaPoint {
    float x = 0.0f;
    float y = 0.0f;
};

struct AaShapeOptions {
    float aa_width = kAaDefaultWidth;
    float softness = 0.0f;
    float opacity = 1.0f;
    // RoundedRect / Ellipse: inward border width (pixels) and whether only
    // the border is painted (stroke_only) or the whole fill.
    float border_width = 0.0f;
    bool stroke_only = false;
    // Rotation in radians around the shape center (RoundedRect, Ellipse, Arc).
    float rotation = 0.0f;
    // Gradient end color + geometry. Linear uses (grad_x0,grad_y0) ->
    // (grad_x1,grad_y1); Radial uses center (grad_x0,grad_y0) and grad_x1 as
    // radius. None paints color0 only.
    AaGradient gradient = AaGradient::None;
    AaColor color_to{};
    float grad_x0 = 0.0f;
    float grad_y0 = 0.0f;
    float grad_x1 = 0.0f;
    float grad_y1 = 0.0f;
};

// Layout shared with shaders/instanced_shapes.wgsl (15 x vec4 = 60 floats).
// Apps normally only touch it through AaInstanceList / InstancedShapes; it is
// public so custom renderers (and Canvas2D in this repo) can upload batches
// through the same WGSL contract.
struct AaGpuInstance {
    float rect[4] = {0.0f, 0.0f, 0.0f, 0.0f};   // padded AABB x,y,w,h
    float color0[4] = {1.0f, 1.0f, 1.0f, 1.0f}; // straight RGBA
    float color1[4] = {1.0f, 1.0f, 1.0f, 1.0f}; // straight RGBA gradient end
    float params[4] = {0.0f, 0.0f, 0.0f, 1.0f}; // kind, border_width, radius, aa_width
    float xform[4] = {0.0f, 0.0f, 1.0f, 0.0f};  // cx, cy, cos(rot), sin(rot)
    float shape[4] = {0.0f, 0.0f, 0.0f, 0.0f};  // half.x, half.y, thickness, count
    float arc[4] = {0.0f, 0.0f, 0.0f, 0.0f};    // start, sweep, 0, 0
    float p0[4] = {0.0f, 0.0f, 0.0f, 0.0f};     // capsule a.xy, b.xy
    float p1[4] = {0.0f, 0.0f, 0.0f, 0.0f};     // gradient origin.xy, axis.xy / radius
    float poly[4][4] = {{}};                    // up to 8 points (world xy pairs)
    float meta[4] = {0.0f, 0.0f, 0.0f, 0.0f};   // softness, gradient_mode, 0, flags
    float clip[4] = {0.0f, 0.0f, 0.0f, 0.0f};   // clip x,y,w,h (w<=0 = none)
};
static_assert(sizeof(AaGpuInstance) == kAaInstanceBytes, "AaGpuInstance layout must match WGSL");

class AaInstanceList {
public:
    void clear() noexcept { instances_.clear(); rejected_ = 0; }
    void reserve(size_t count) { instances_.reserve(count); }
    [[nodiscard]] size_t size() const noexcept { return instances_.size(); }
    [[nodiscard]] bool empty() const noexcept { return instances_.empty(); }
    [[nodiscard]] const AaGpuInstance* data() const noexcept { return instances_.data(); }
    [[nodiscard]] AaGpuInstance* data() noexcept { return instances_.data(); }
    [[nodiscard]] std::span<const AaGpuInstance> instances() const noexcept {
        return instances_;
    }
    [[nodiscard]] const AaGpuInstance* back() const noexcept {
        return instances_.empty() ? nullptr : &instances_.back();
    }
    [[nodiscard]] uint32_t rejected() const noexcept { return rejected_; }
    void reset_rejected() noexcept { rejected_ = 0; }
    // Sets the clip rectangle applied to the most recently added instance.
    void set_last_clip(float x, float y, float w, float h) noexcept {
        if (!instances_.empty()) {
            auto& c = instances_.back().clip;
            c[0] = x; c[1] = y; c[2] = w; c[3] = h;
        }
    }

    uint32_t add_round_rect(float x, float y, float w, float h, float radius,
                            const AaColor& color, const AaShapeOptions& options = {});
    uint32_t add_ellipse(float cx, float cy, float rx, float ry, const AaColor& color,
                         const AaShapeOptions& options = {});
    uint32_t add_capsule(float x0, float y0, float x1, float y1, float thickness,
                         const AaColor& color, const AaShapeOptions& options = {});
    uint32_t add_arc(float cx, float cy, float rx, float ry, float thickness,
                     float start_rad, float sweep_rad, const AaColor& color,
                     const AaShapeOptions& options = {});
    uint32_t add_polygon(std::span<const AaPoint> points, const AaColor& color,
                         const AaShapeOptions& options = {});
    uint32_t add_triangle(const AaPoint& a, const AaPoint& b, const AaPoint& c,
                          const AaColor& color, const AaShapeOptions& options = {});

private:
    bool admit_() {
        if (instances_.size() >= kAaMaxInstances) {
            ++rejected_;
            return false;
        }
        return true;
    }
    std::vector<AaGpuInstance> instances_{};
    uint32_t rejected_ = 0;
};

struct InstancedShapesStats {
    uint32_t instances = 0;
    uint32_t capacity = 0;
    uint32_t rejected = 0;
    uint64_t uploads = 0;
    uint64_t buffer_grows = 0;
    uint64_t draws = 0;
    bool pipeline_ready = false;
};

class InstancedShapes {
public:
    InstancedShapes() = default;
    // `color_format` must match the render target the batch is drawn into.
    InstancedShapes(const Device& device, uint32_t initial_capacity = 256,
                    TextureFormat color_format = TextureFormat::RGBA8Unorm);

    bool init(const Device& device, uint32_t initial_capacity = 256,
              TextureFormat color_format = TextureFormat::RGBA8Unorm,
              std::string* error = nullptr);
    [[nodiscard]] bool valid() const;
    [[nodiscard]] const std::string& error() const { return error_; }

    void clear() noexcept { list_.clear(); }
    void reserve(uint32_t count) { list_.reserve(count); }
    [[nodiscard]] uint32_t size() const noexcept { return uint32_t(list_.size()); }
    [[nodiscard]] uint32_t rejected() const noexcept { return list_.rejected(); }
    [[nodiscard]] const AaGpuInstance* back() const noexcept { return list_.back(); }
    [[nodiscard]] std::span<const AaGpuInstance> instances() const noexcept {
        return list_.instances();
    }
    void set_last_clip(float x, float y, float w, float h) noexcept {
        list_.set_last_clip(x, y, w, h);
    }

    uint32_t add_round_rect(float x, float y, float w, float h, float radius,
                            const AaColor& color, const AaShapeOptions& options = {}) {
        return list_.add_round_rect(x, y, w, h, radius, color, options);
    }
    uint32_t add_ellipse(float cx, float cy, float rx, float ry, const AaColor& color,
                         const AaShapeOptions& options = {}) {
        return list_.add_ellipse(cx, cy, rx, ry, color, options);
    }
    uint32_t add_capsule(float x0, float y0, float x1, float y1, float thickness,
                         const AaColor& color, const AaShapeOptions& options = {}) {
        return list_.add_capsule(x0, y0, x1, y1, thickness, color, options);
    }
    uint32_t add_arc(float cx, float cy, float rx, float ry, float thickness,
                     float start_rad, float sweep_rad, const AaColor& color,
                     const AaShapeOptions& options = {}) {
        return list_.add_arc(cx, cy, rx, ry, thickness, start_rad, sweep_rad, color, options);
    }
    uint32_t add_polygon(std::span<const AaPoint> points, const AaColor& color,
                         const AaShapeOptions& options = {}) {
        return list_.add_polygon(points, color, options);
    }
    uint32_t add_triangle(const AaPoint& a, const AaPoint& b, const AaPoint& c,
                          const AaColor& color, const AaShapeOptions& options = {}) {
        return list_.add_triangle(a, b, c, color, options);
    }

    // Logical resolution used to map world coordinates to clip space. Call
    // before upload() when the target size changes.
    void set_resolution(float width, float height) noexcept {
        resolution_[0] = width > 0.0f ? width : 1.0f;
        resolution_[1] = height > 0.0f ? height : 1.0f;
    }

    // Uploads all queued instances and the globals uniform. Grows the storage
    // buffer only when needed; validates the device storage-buffer limit and
    // returns false with a clear error on failure.
    bool upload(std::string* error = nullptr);
    // Draws the uploaded batch through a public RenderPass. Binds its own
    // pipeline + bind group (group 0); count=0 draws all uploaded instances.
    void draw(RenderPass& pass, uint32_t first_instance = 0, uint32_t instance_count = 0);

    [[nodiscard]] InstancedShapesStats stats() const;
    [[nodiscard]] const Pipeline& pipeline() const { return pipeline_; }

private:
    const Device* device_ = nullptr;
    AaInstanceList list_{};
    TextureFormat format_ = TextureFormat::RGBA8Unorm;
    Buffer instance_buffer_{};
    Buffer globals_buffer_{};
    BindGroupLayout layout_{};
    BindGroup bind_group_{};
    std::shared_ptr<PipelineCache> cache_{};
    Pipeline pipeline_{};
    uint32_t capacity_ = 0;
    uint32_t uploaded_count_ = 0;
    uint32_t max_capacity_ = 0;
    float resolution_[2] = {1.0f, 1.0f};
    uint64_t uploads_ = 0;
    uint64_t buffer_grows_ = 0;
    uint64_t draws_ = 0;
    std::string error_{};
};

} // namespace bamboo::gpu
