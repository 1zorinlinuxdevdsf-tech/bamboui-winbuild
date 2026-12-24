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

#include <bamboo/gpu/InstancedShapes.hpp>

#include "assets/embedded_assets.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace bamboo::gpu {

namespace {
bool finite(float v) { return std::isfinite(v); }
bool finite_color(const AaColor& c) {
    return finite(c.r) && finite(c.g) && finite(c.b) && finite(c.a);
}
float clampf(float v, float lo, float hi) { return std::min(hi, std::max(lo, v)); }
float effective_pad(const AaShapeOptions& o) {
    // Room for the analytic fwidth ramp + softness + 1 logical pixel margin.
    return 2.0f + clampf(o.softness, 0.0f, 512.0f) +
           clampf(o.aa_width, kAaMinAaWidth, 16.0f);
}
void write_color(float out[4], const AaColor& c, float opacity) {
    out[0] = c.r; out[1] = c.g; out[2] = c.b;
    out[3] = clampf(c.a * clampf(opacity, 0.0f, 1.0f), 0.0f, 1.0f);
}
void write_options(AaGpuInstance& inst, AaShapeKind kind, const AaColor& color,
                   const AaShapeOptions& o) {
    write_color(inst.color0, color, o.opacity);
    write_color(inst.color1, o.color_to, o.opacity);
    inst.params[0] = float(kind);
    inst.params[1] = std::max(0.0f, o.border_width);
    inst.params[2] = 0.0f;
    inst.params[3] = clampf(o.aa_width, kAaMinAaWidth, 16.0f);
    inst.meta[0] = std::max(0.0f, o.softness);
    inst.meta[1] = float(o.gradient);
    inst.meta[2] = 0.0f;
    inst.meta[3] = o.stroke_only ? 1.0f : 0.0f;
    inst.xform[2] = std::cos(o.rotation);
    inst.xform[3] = std::sin(o.rotation);
    if (o.gradient == AaGradient::Linear) {
        const float dx = o.grad_x1 - o.grad_x0;
        const float dy = o.grad_y1 - o.grad_y0;
        const float len2 = dx * dx + dy * dy;
        inst.p1[0] = o.grad_x0 + dx * 0.5f;
        inst.p1[1] = o.grad_y0 + dy * 0.5f;
        if (len2 > 1e-8f) {
            inst.p1[2] = dx / len2;
            inst.p1[3] = dy / len2;
        }
    } else if (o.gradient == AaGradient::Radial) {
        inst.p1[0] = o.grad_x0;
        inst.p1[1] = o.grad_y0;
        inst.p1[2] = std::max(0.0001f, o.grad_x1);
        inst.p1[3] = 0.0f;
    }
}
void set_rect(AaGpuInstance& inst, float x, float y, float w, float h) {
    inst.rect[0] = x;
    inst.rect[1] = y;
    inst.rect[2] = w;
    inst.rect[3] = h;
}
} // namespace

uint32_t AaInstanceList::add_round_rect(float x, float y, float w, float h, float radius,
                                        const AaColor& color,
                                        const AaShapeOptions& options) {
    if (instances_.size() >= kAaMaxInstances) {
        ++rejected_;
        return kAaInvalidIndex;
    }
    if (!finite(x) || !finite(y) || !finite(w) || !finite(h) || !finite(radius) ||
        w <= 0.0f || h <= 0.0f || !finite_color(color) || !finite_color(options.color_to)) {
        ++rejected_;
        return kAaInvalidIndex;
    }
    AaGpuInstance inst{};
    write_options(inst, AaShapeKind::RoundedRect, color, options);
    const float pad = effective_pad(options);
    const float cx = x + w * 0.5f;
    const float cy = y + h * 0.5f;
    inst.xform[0] = cx;
    inst.xform[1] = cy;
    inst.params[2] = std::min(std::max(0.0f, radius), std::min(w, h) * 0.5f);
    inst.shape[0] = w * 0.5f;
    inst.shape[1] = h * 0.5f;
    const float cs = std::fabs(inst.xform[2]);
    const float sn = std::fabs(inst.xform[3]);
    const float dx = w * 0.5f * cs + h * 0.5f * sn;
    const float dy = w * 0.5f * sn + h * 0.5f * cs;
    set_rect(inst, cx - dx - pad, cy - dy - pad, dx * 2.0f + pad * 2.0f,
             dy * 2.0f + pad * 2.0f);
    instances_.push_back(inst);
    return uint32_t(instances_.size() - 1);
}

uint32_t AaInstanceList::add_ellipse(float cx, float cy, float rx, float ry,
                                     const AaColor& color, const AaShapeOptions& options) {
    if (instances_.size() >= kAaMaxInstances) {
        ++rejected_;
        return kAaInvalidIndex;
    }
    if (!finite(cx) || !finite(cy) || !finite(rx) || !finite(ry) || rx <= 0.0f || ry <= 0.0f ||
        !finite_color(color) || !finite_color(options.color_to)) {
        ++rejected_;
        return kAaInvalidIndex;
    }
    AaGpuInstance inst{};
    write_options(inst, AaShapeKind::Ellipse, color, options);
    const float pad = effective_pad(options);
    inst.xform[0] = cx;
    inst.xform[1] = cy;
    inst.shape[0] = rx;
    inst.shape[1] = ry;
    const float cs = inst.xform[2];
    const float sn = inst.xform[3];
    const float dx = std::sqrt(rx * rx * cs * cs + ry * ry * sn * sn);
    const float dy = std::sqrt(rx * rx * sn * sn + ry * ry * cs * cs);
    set_rect(inst, cx - dx - pad, cy - dy - pad, dx * 2.0f + pad * 2.0f,
             dy * 2.0f + pad * 2.0f);
    instances_.push_back(inst);
    return uint32_t(instances_.size() - 1);
}

uint32_t AaInstanceList::add_capsule(float x0, float y0, float x1, float y1, float thickness,
                                     const AaColor& color, const AaShapeOptions& options) {
    if (instances_.size() >= kAaMaxInstances) {
        ++rejected_;
        return kAaInvalidIndex;
    }
    if (!finite(x0) || !finite(y0) || !finite(x1) || !finite(y1) || !finite(thickness) ||
        thickness <= 0.0f || !finite_color(color) || !finite_color(options.color_to)) {
        ++rejected_;
        return kAaInvalidIndex;
    }
    AaGpuInstance inst{};
    write_options(inst, AaShapeKind::Capsule, color, options);
    const float pad = effective_pad(options);
    const float half = thickness * 0.5f;
    const float minx = std::min(x0, x1) - half - pad;
    const float miny = std::min(y0, y1) - half - pad;
    const float maxx = std::max(x0, x1) + half + pad;
    const float maxy = std::max(y0, y1) + half + pad;
    set_rect(inst, minx, miny, maxx - minx, maxy - miny);
    inst.shape[2] = thickness;
    inst.arc[0] = 0.0f;
    inst.arc[1] = 0.0f;
    inst.p0[0] = x0; inst.p0[1] = y0;
    inst.p0[2] = x1; inst.p0[3] = y1;
    instances_.push_back(inst);
    return uint32_t(instances_.size() - 1);
}

uint32_t AaInstanceList::add_arc(float cx, float cy, float rx, float ry, float thickness,
                                 float start_rad, float sweep_rad, const AaColor& color,
                                 const AaShapeOptions& options) {
    if (instances_.size() >= kAaMaxInstances) {
        ++rejected_;
        return kAaInvalidIndex;
    }
    if (!finite(cx) || !finite(cy) || !finite(rx) || !finite(ry) || !finite(thickness) ||
        !finite(start_rad) || !finite(sweep_rad) || rx <= 0.0f || ry <= 0.0f ||
        thickness <= 0.0f || !finite_color(color) || !finite_color(options.color_to)) {
        ++rejected_;
        return kAaInvalidIndex;
    }
    AaGpuInstance inst{};
    write_options(inst, AaShapeKind::Arc, color, options);
    const float pad = effective_pad(options);
    inst.xform[0] = cx;
    inst.xform[1] = cy;
    inst.shape[0] = rx;
    inst.shape[1] = ry;
    inst.shape[2] = thickness;
    inst.arc[0] = start_rad;
    inst.arc[1] = sweep_rad;
    const float half = thickness * 0.5f;
    // Conservative rotated AABB of the full ellipse ring.
    const float cs = std::fabs(inst.xform[2]);
    const float sn = std::fabs(inst.xform[3]);
    const float dx = std::sqrt(rx * rx * cs * cs + ry * ry * sn * sn) + half + pad;
    const float dy = std::sqrt(rx * rx * sn * sn + ry * ry * cs * cs) + half + pad;
    set_rect(inst, cx - dx, cy - dy, dx * 2.0f, dy * 2.0f);
    instances_.push_back(inst);
    return uint32_t(instances_.size() - 1);
}

uint32_t AaInstanceList::add_polygon(std::span<const AaPoint> points, const AaColor& color,
                                     const AaShapeOptions& options) {
    if (instances_.size() >= kAaMaxInstances) {
        ++rejected_;
        return kAaInvalidIndex;
    }
    if (points.size() < 3 || points.size() > kAaMaxPolygonPoints || !finite_color(color) ||
        !finite_color(options.color_to)) {
        ++rejected_;
        return kAaInvalidIndex;
    }
    AaGpuInstance inst{};
    write_options(inst, AaShapeKind::Polygon, color, options);
    inst.meta[3] = 0.0f; // polygon is fill-only in this contract
    inst.params[1] = 0.0f;
    inst.params[2] = 0.0f;
    float minx = points[0].x, miny = points[0].y;
    float maxx = points[0].x, maxy = points[0].y;
    for (size_t i = 0; i < points.size(); ++i) {
        if (!finite(points[i].x) || !finite(points[i].y)) {
            ++rejected_;
            return kAaInvalidIndex;
        }
        minx = std::min(minx, points[i].x);
        miny = std::min(miny, points[i].y);
        maxx = std::max(maxx, points[i].x);
        maxy = std::max(maxy, points[i].y);
        const int word = int(i / 2);
        const int pair = int(i % 2);
        inst.poly[word][pair * 2 + 0] = points[i].x;
        inst.poly[word][pair * 2 + 1] = points[i].y;
    }
    const float pad = effective_pad(options);
    set_rect(inst, minx - pad, miny - pad, (maxx - minx) + pad * 2.0f,
             (maxy - miny) + pad * 2.0f);
    inst.shape[3] = float(points.size());
    inst.xform[0] = (minx + maxx) * 0.5f;
    inst.xform[1] = (miny + maxy) * 0.5f;
    instances_.push_back(inst);
    return uint32_t(instances_.size() - 1);
}

uint32_t AaInstanceList::add_triangle(const AaPoint& a, const AaPoint& b, const AaPoint& c,
                                      const AaColor& color, const AaShapeOptions& options) {
    AaPoint pts[3] = {a, b, c};
    const uint32_t idx = add_polygon(std::span<const AaPoint>(pts, 3), color, options);
    if (idx != kAaInvalidIndex) instances_[idx].params[0] = float(AaShapeKind::Triangle);
    return idx;
}

// ── GPU batch ───────────────────────────────────────────────────────────────
bool InstancedShapes::init(const Device& device, uint32_t initial_capacity,
                           TextureFormat color_format, std::string* error) {
    device_ = &device;
    format_ = color_format;
    error_.clear();
    pipeline_ = {};
    bind_group_ = {};
    layout_ = {};
    instance_buffer_ = {};
    globals_buffer_ = {};
    capacity_ = 0;
    uploaded_count_ = 0;
    uploads_ = buffer_grows_ = draws_ = 0;
    if (!device.valid()) {
        error_ = "instanced shapes: invalid GPU device";
        if (error) *error = error_;
        return false;
    }
    const GpuLimits limits = device.limits();
    const uint64_t max_bytes = limits.max_storage_buffer_binding_size;
    max_capacity_ = uint32_t(std::min<uint64_t>(kAaMaxInstances, max_bytes / kAaInstanceBytes));
    if (max_capacity_ == 0) {
        error_ = "instanced shapes: storage buffer limit too small for one instance";
        if (error) *error = error_;
        return false;
    }
    uint32_t want = std::max(1u, std::min(initial_capacity, max_capacity_));

    ShaderDesc sd;
    sd.label = "bamboo instanced shapes";
    sd.wgsl = std::string(assets::builtin_instanced_shapes_wgsl());
    ShaderModule module = device.compile_shader(sd);
    if (!module.valid()) {
        error_ = "instanced shapes: WGSL error: " + module.diagnostics();
        if (error) *error = error_;
        return false;
    }
    BindGroupLayoutDesc ld;
    ld.label = "bamboo instanced shapes layout";
    ld.entries = {
        {0, ShaderStage::Vertex | ShaderStage::Fragment,
         BindGroupLayoutEntry::Kind::UniformBuffer, 16, false, true},
        {1, ShaderStage::Vertex | ShaderStage::Fragment,
         BindGroupLayoutEntry::Kind::StorageBuffer, 0, false, true},
    };
    layout_ = device.create_bind_group_layout(ld);
    if (!layout_.valid()) {
        error_ = "instanced shapes: bind group layout failed";
        if (error) *error = error_;
        return false;
    }
    BufferDesc gd;
    gd.size = 16;
    gd.usage = BufferUsage::Uniform | BufferUsage::CopyDst;
    gd.label = "bamboo instanced shapes globals";
    globals_buffer_ = device.create_buffer(gd);
    if (!globals_buffer_.valid()) {
        error_ = "instanced shapes: globals buffer failed";
        if (error) *error = error_;
        return false;
    }
    BufferDesc bd;
    bd.size = uint64_t(want) * kAaInstanceBytes;
    bd.usage = BufferUsage::Storage | BufferUsage::CopyDst;
    bd.label = "bamboo instanced shapes instances";
    instance_buffer_ = device.create_buffer(bd);
    if (!instance_buffer_.valid()) {
        error_ = "instanced shapes: instance buffer failed";
        if (error) *error = error_;
        return false;
    }
    capacity_ = want;
    cache_ = device.create_pipeline_cache(8);
    PipelineDesc pd;
    pd.label = "bamboo instanced shapes";
    pd.shader = module;
    pd.vertex_entry = "vs_main";
    pd.fragment_entry = "fs_main";
    pd.layouts = {layout_};
    pd.color_format = color_format;
    pd.blend = BlendMode::Premultiplied;
    pd.topology = Topology::TriangleList;
    pipeline_ = cache_->get_or_create(pd);
    if (!pipeline_.valid()) {
        error_ = "instanced shapes: pipeline failed: " + pipeline_.diagnostics();
        if (error) *error = error_;
        return false;
    }
    BindGroupEntry entries[2]{};
    entries[0].binding = 0;
    entries[0].kind = BindGroupEntry::Kind::Buffer;
    entries[0].buffer = globals_buffer_;
    entries[0].size = 16;
    entries[1].binding = 1;
    entries[1].kind = BindGroupEntry::Kind::Buffer;
    entries[1].buffer = instance_buffer_;
    entries[1].size = uint64_t(capacity_) * kAaInstanceBytes;
    bind_group_ = device.create_bind_group(layout_, entries);
    if (!bind_group_.valid()) {
        error_ = "instanced shapes: bind group failed";
        if (error) *error = error_;
        return false;
    }
    const float globals[4] = {resolution_[0], resolution_[1], 0.0f, 0.0f};
    device.write_buffer(globals_buffer_, 0,
                        std::span<const uint8_t>(reinterpret_cast<const uint8_t*>(globals),
                                                 sizeof(globals)));
    return true;
}

InstancedShapes::InstancedShapes(const Device& device, uint32_t initial_capacity,
                                 TextureFormat color_format) {
    init(device, initial_capacity, color_format, nullptr);
}

bool InstancedShapes::valid() const {
    return device_ && device_->valid() && pipeline_.valid() && bind_group_.valid() &&
           instance_buffer_.valid() && layout_.valid();
}

bool InstancedShapes::upload(std::string* error) {
    if (!valid()) {
        error_ = "instanced shapes: batch is not initialized";
        if (error) *error = error_;
        return false;
    }
    const size_t count = list_.size();
    if (count > max_capacity_) {
        error_ = "instanced shapes: " + std::to_string(count) +
                 " instances exceed the device storage limit (" +
                 std::to_string(max_capacity_) + ")";
        if (error) *error = error_;
        return false;
    }
    bool regrow = false;
    if (count > capacity_) {
        uint64_t next = std::max<uint64_t>(capacity_ ? capacity_ : 1u, 1u);
        while (next < count) next *= 2u;
        next = std::min<uint64_t>(next, max_capacity_);
        const uint64_t bytes = next * kAaInstanceBytes;
        if (bytes > device_->limits().max_storage_buffer_binding_size) {
            error_ = "instanced shapes: instance buffer exceeds max_storage_buffer_binding_size";
            if (error) *error = error_;
            return false;
        }
        BufferDesc bd;
        bd.size = bytes;
        bd.usage = BufferUsage::Storage | BufferUsage::CopyDst;
        bd.label = "bamboo instanced shapes instances";
        Buffer grown = device_->create_buffer(bd);
        if (!grown.valid()) {
            error_ = "instanced shapes: could not grow instance buffer";
            if (error) *error = error_;
            return false;
        }
        instance_buffer_ = grown;
        capacity_ = uint32_t(next);
        ++buffer_grows_;
        regrow = true;
    }
    if (regrow) {
        BindGroupEntry entries[2]{};
        entries[0].binding = 0;
        entries[0].kind = BindGroupEntry::Kind::Buffer;
        entries[0].buffer = globals_buffer_;
        entries[0].size = 16;
        entries[1].binding = 1;
        entries[1].kind = BindGroupEntry::Kind::Buffer;
        entries[1].buffer = instance_buffer_;
        entries[1].size = uint64_t(capacity_) * kAaInstanceBytes;
        bind_group_ = device_->create_bind_group(layout_, entries);
        if (!bind_group_.valid()) {
            error_ = "instanced shapes: bind group rebuild failed";
            if (error) *error = error_;
            return false;
        }
    }
    if (count > 0) {
        const auto bytes = std::span<const uint8_t>(
            reinterpret_cast<const uint8_t*>(list_.data()), count * kAaInstanceBytes);
        device_->write_buffer(instance_buffer_, 0, bytes);
    }
    const float globals[4] = {resolution_[0], resolution_[1], 0.0f, 0.0f};
    device_->write_buffer(globals_buffer_, 0,
                          std::span<const uint8_t>(reinterpret_cast<const uint8_t*>(globals),
                                                   sizeof(globals)));
    uploaded_count_ = uint32_t(count);
    ++uploads_;
    return true;
}

void InstancedShapes::draw(RenderPass& pass, uint32_t first_instance, uint32_t instance_count) {
    if (!valid() || uploaded_count_ == 0) return;
    if (first_instance >= uploaded_count_) return;
    uint32_t count = instance_count == 0 ? uploaded_count_ - first_instance : instance_count;
    count = std::min(count, uploaded_count_ - first_instance);
    if (count == 0) return;
    pass.set_pipeline(pipeline_);
    pass.set_bind_group(0, bind_group_);
    pass.draw(6, count, 0, first_instance);
    ++draws_;
}

InstancedShapesStats InstancedShapes::stats() const {
    InstancedShapesStats out;
    out.instances = uint32_t(list_.size());
    out.capacity = capacity_;
    out.rejected = list_.rejected();
    out.uploads = uploads_;
    out.buffer_grows = buffer_grows_;
    out.draws = draws_;
    out.pipeline_ready = pipeline_.valid();
    return out;
}

} // namespace bamboo::gpu
