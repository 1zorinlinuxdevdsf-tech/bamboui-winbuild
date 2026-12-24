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

#include "../../renderer.hpp"

#include "bamboo_shaders.hpp"

#include <bamboo/core/bench.hpp>

#include <algorithm>
#include <chrono>
#include <cmath>

namespace bamboo::render {

namespace {

// The shader's uniform block: 21 vec4 (see Params in liquid_glass.wgsl).
constexpr uint32_t kParamsFloats = 84;
constexpr uint32_t kParamsBytes = kParamsFloats * 4;
// The reference kit's design height: every glass is 120 design units tall.
constexpr float kDesignHeight = 120.0f;
// Values from the reference engine (glass-layer.tsx / engine.ts, at rest).
constexpr float kBevel = kDesignHeight * 0.42f; // lerp(120 * 0.42, 62, press = 0)
constexpr float kRefract = 44.0f;                // lerp(44, 37, press = 0)
constexpr float kShadow = 0.12f * 0.55f;         // 0.12 * lerp(0.55, 1, 0)
constexpr float kShadowSoft = 34.0f * 0.6f;      // 34 * lerp(0.6, 1, 0)
constexpr float kShadowOffset = 22.0f * 0.5f;    // 22 * lerp(0.5, 1, 0)
// MIRROR
constexpr float kMirrorLine = 1.0f, kMirrorBand = 0.7f, kMirrorDepth = 0.58f;
constexpr float kMirrorFall = 1.0f, kMirrorSoft = 1.0f, kMirrorGain = 1.8f;
constexpr float kMirrorDim = 0.65f, kMirrorUnder = 0.08f, kMirrorUnderFull = 0.24f;
constexpr float kMirrorReach = 0.55f, kMirrorReachMin = 24.0f, kMirrorReachMax = 96.0f;
constexpr float kMirrorNear = 0.25f, kMirrorMid = 0.35f, kMirrorFar = 0.4f;
constexpr float kMirrorBounce = 0.6f, kMirrorTint = 1.0f;

float clamp01(float v) { return std::clamp(v, 0.0f, 1.0f); }

struct RectF {
    float x0, y0, x1, y1;
};

RectF intersect(RectF a, RectF b) {
    return RectF{std::max(a.x0, b.x0), std::max(a.y0, b.y0), std::min(a.x1, b.x1),
                 std::min(a.y1, b.y1)};
}

} // namespace

void Renderer::init_liquid_glass_pipelines(const wgpu::Device& device,
                                           wgpu::TextureFormat format) {
    if (m_glass_ready) return;
    m_glass_shader = make_wgsl(device, kLiquidGlassWGSL, "bamboo liquid glass");

    wgpu::BindGroupLayoutEntry entry{};
    entry.binding = 0;
    entry.visibility = wgpu::ShaderStage::Vertex | wgpu::ShaderStage::Fragment;
    entry.buffer.type = wgpu::BufferBindingType::Uniform;
    entry.buffer.minBindingSize = kParamsBytes;
    wgpu::BindGroupLayoutDescriptor layout_desc{};
    layout_desc.entryCount = 1;
    layout_desc.entries = &entry;
    m_glass_layout = device.CreateBindGroupLayout(&layout_desc);

    wgpu::BindGroupLayout groups[3] = {m_tri_layout, m_composite_layout, m_glass_layout};
    wgpu::PipelineLayoutDescriptor pl{};
    pl.bindGroupLayoutCount = 3;
    pl.bindGroupLayouts = groups;
    m_glass_pipeline_layout = device.CreatePipelineLayout(&pl);

    // Premultiplied blend, like the blur composite.
    wgpu::BlendState blend{};
    blend.color.operation = wgpu::BlendOperation::Add;
    blend.color.srcFactor = wgpu::BlendFactor::One;
    blend.color.dstFactor = wgpu::BlendFactor::OneMinusSrcAlpha;
    blend.alpha.operation = wgpu::BlendOperation::Add;
    blend.alpha.srcFactor = wgpu::BlendFactor::One;
    blend.alpha.dstFactor = wgpu::BlendFactor::OneMinusSrcAlpha;
    wgpu::ColorTargetState target{};
    target.format = format;
    target.blend = &blend;
    target.writeMask = wgpu::ColorWriteMask::All;
    wgpu::FragmentState fragment{};
    fragment.module = m_glass_shader;
    fragment.entryPoint = "fs_glass";
    fragment.targetCount = 1;
    fragment.targets = &target;
    wgpu::RenderPipelineDescriptor desc{};
    desc.label = "bamboo liquid glass pipeline";
    desc.layout = m_glass_pipeline_layout;
    desc.vertex.module = m_glass_shader;
    desc.vertex.entryPoint = "vs_glass";
    desc.vertex.bufferCount = 0;
    desc.primitive.topology = wgpu::PrimitiveTopology::TriangleList;
    desc.multisample.count = 1;
    desc.fragment = &fragment;
    m_glass_pipeline = device.CreateRenderPipeline(&desc);

    m_glass_ready = bool(m_glass_pipeline);
}

void Renderer::execute_liquid_glass_op(const BlurOp& op, wgpu::CommandEncoder& encoder,
                                       const wgpu::BindGroup& globals_bg, float scale) {
    // Lazy: an app that never draws glass never compiles this shader.
    if (!m_glass_ready) init_liquid_glass_pipelines(m_device, m_format);
    if (!m_glass_ready) return;
    const LiquidGlass& g = op.glass;

    // ── the lens, as glass-layer.tsx builds it ──────────────────────────────
    const float w = op.node[2];
    const float h = op.node[3];
    if (w <= 1.0f || h <= 1.0f) return;
    const float unit_css = h / kDesignHeight;      // logical px per design unit
    const float unit_dev = unit_css * scale;       // device px per design unit
    const float half_x = std::max(w * 0.5f / unit_css, 0.5f);
    const float half_y = std::max(h * 0.5f / unit_css, 0.5f);
    const float min_half_px = std::min(w, h) * 0.5f;

    // A corner as round as the shorter half is a pill (corner === null).
    float corner_px = 0.0f;
    for (float r : op.radius) corner_px = std::max(corner_px, r);
    const bool pill = corner_px >= min_half_px - 0.5f;
    const float bevel_base = g.bevel > 0.0f ? g.bevel / unit_css : kBevel;
    const float bevel = std::max(
        pill ? bevel_base : std::min(bevel_base, (corner_px / unit_css) * 1.2f), 2.0f);
    const float band = pill ? 0.0f : bevel_base * 0.35f;
    const float max_corner = std::max(0.0f, (min_half_px - 0.5f) / unit_css);
    auto corner_d = [&](float r_px) {
        if (pill) return max_corner;
        return std::max(0.0f, std::min(r_px, min_half_px - 0.5f) / unit_css);
    };
    const float corners[4] = {corner_d(op.radius[0]), corner_d(op.radius[1]),
                              corner_d(op.radius[2]), corner_d(op.radius[3])};
    auto field = [&](float c) { return std::min(std::max(c, band), max_corner); };
    const float radius = std::max({corners[0], corners[1], corners[2], corners[3]});

    const float strength = std::clamp(g.light, 1e-4f, 3.0f);
    const float tint = clamp01(g.tint);
    const float clear = clamp01((1.0f - tint) / 0.4f);
    const float mirror = strength * std::max(0.0f, g.mirror) * clear;
    const float reached = std::clamp(h * kMirrorReach, kMirrorReachMin, kMirrorReachMax);
    const float deep = kMirrorDepth * std::max(1.0f, std::min({w * 0.5f, h * 0.5f, reached})) / unit_css;
    const float refract = kRefract * std::max(0.0f, g.refraction);
    const float shadow_px = (kShadowOffset * 1.6f + kShadowSoft * 1.5f) * unit_css;

    // ── where it draws: the node plus room for its drop shadow, inside the clip
    const RectF node{op.node[0], op.node[1], op.node[0] + w, op.node[1] + h};
    const RectF clip{op.clip[0], op.clip[1], op.clip[0] + op.clip[2], op.clip[1] + op.clip[3]};
    const RectF view{0.0f, 0.0f, float(m_target_w) / scale, float(m_target_h) / scale};
    const float side_room = kShadowSoft * 1.5f * unit_css;
    RectF quad{node.x0 - side_room, node.y0 - 4.0f, node.x1 + side_room, node.y1 + shadow_px};
    quad = intersect(intersect(quad, clip), view);
    if (quad.x1 <= quad.x0 || quad.y1 <= quad.y0) return;

    // ── the backdrop it reads: the quad plus the bend and the mirror's reach
    const float bend_px = refract * unit_css * (1.0f + 0.35f * std::max(0.0f, g.dispersion));
    const float pad_logical = std::max(2.0f * reached, bend_px) + 8.0f;
    const int view_w = int(m_target_w);
    const int view_h = int(m_target_h);
    const int sx0 = std::clamp(int(std::floor((quad.x0 - pad_logical) * scale)), 0, view_w);
    const int sy0 = std::clamp(int(std::floor((quad.y0 - pad_logical) * scale)), 0, view_h);
    const int sx1 = std::clamp(int(std::ceil((quad.x1 + pad_logical) * scale)), 0, view_w);
    const int sy1 = std::clamp(int(std::ceil((quad.y1 + pad_logical) * scale)), 0, view_h);
    const uint32_t sw = uint32_t(std::max(1, sx1 - sx0));
    const uint32_t sh = uint32_t(std::max(1, sy1 - sy0));
    // The deepest blur level the shader reads: the rim's mirror (its soft
    // patch spans the reach), the clear glass's edge blur and the frost.
    const float lod_mirror = std::log2(std::max(reached * scale, 1.0f));
    const float lod_edge = 2.2f + std::log2(std::max(unit_dev / 2.27f, 1e-3f));
    const float lod_frost =
        g.blur > 0.0f ? std::log2(std::max(g.blur * 0.8f * scale, 1.0f)) : 0.0f;
    BackdropCopy backdrop{};
    if (!capture_backdrop(encoder, uint32_t(sx0), uint32_t(sy0), sw, sh,
                          std::max({lod_mirror, lod_edge, lod_frost}) + 1.0f, backdrop)) {
        return;
    }

    const float crop_x = float(sx0) / scale;
    const float crop_y = float(sy0) / scale;
    const float center_x = (node.x0 + w * 0.5f - crop_x) / unit_css;
    const float center_y = (node.y0 + h * 0.5f - crop_y) / unit_css;
    // The rim light leans towards the pointer (the reference's aimOf): the
    // angle turns in half-degree steps, and with no pointer it stays put.
    float angle = g.light_angle * 3.14159265358979f / 180.0f;
    float light_mix = 0.0f;
    if (g.cursor_light && m_pointer.inside) {
        const float dx = m_pointer.x - (node.x0 + w * 0.5f);
        const float dy = m_pointer.y - (node.y0 + h * 0.5f);
        if (std::hypot(dx, dy) > 0.5f) {
            angle = std::round(std::atan2(dy, dx) * (360.0f / 3.14159265358979f)) *
                    3.14159265358979f / 360.0f;
            light_mix = 1.0f;
        }
    }
    const bool auto_tint = g.tint_color.a == 0;

    // Composite group: only the quad is read by this shader.
    const uint32_t slot = effect_param_slot();
    const float values[20] = {
        quad.x0, quad.y0, quad.x1 - quad.x0, quad.y1 - quad.y0,
        0.0f, 0.0f, 0.0f, 0.0f,
        0.0f, 0.0f, 1.0f, 1.0f,
        op.radius[0], op.radius[1], op.radius[2], op.radius[3],
        node.x0, node.y0, w, h,
    };
    m_queue.WriteBuffer(m_effect_params, slot, values, sizeof(values));

    // Glass params: the original uniforms, 20 vec4 across two 256-byte slots.
    const uint32_t glass_slot = effect_param_slot();
    effect_param_slot(); // the block spans two 256-byte slots
    const float shares = kMirrorNear + kMirrorMid + kMirrorFar;
    const float glass_values[kParamsFloats] = {
        // a0: uSize, uCenter
        backdrop.size, backdrop.size, center_x, center_y,
        // a1: uHalf, uLightDir
        half_x, half_y, std::cos(angle), std::sin(angle),
        // a2: uUnit, uDevicePx, uRadius, uBevel
        unit_dev, 1.0f / unit_dev, radius, bevel,
        // a3: uBodyX, uBand, uFieldRadius, uCssPx
        0.0f, band, field(radius), 1.0f / unit_css,
        // a4: uCorners
        corners[0], corners[1], corners[2], corners[3],
        // a5: uFieldCorners
        field(corners[0]), field(corners[1]), field(corners[2]), field(corners[3]),
        // a6: uRim, uCaustic, uInner, uTopRefl
        0.55f * strength * std::max(0.0f, g.rim), 0.08f * strength, 0.1f * strength,
        0.3f * strength,
        // a7: uTopBase, uRimWidth, uFresnel, uShadow
        0.02f * strength, 1.0f, 0.02f * std::max(0.0f, g.fresnel),
        kShadow * std::max(0.0f, g.shadow),
        // a8: uShadowSoft, uShadowOffset, uShadowFlush, uLightMix
        kShadowSoft, kShadowOffset, 0.0f, light_mix,
        // a9: uEdgeClear, uTextured, uRefract, uMag
        0.2f, 1.0f, refract, std::max(0.0f, g.magnify),
        // a10: uDisp, uBlurCenter, uBlurEdge, uBlurShift
        std::max(0.0f, g.dispersion), 0.35f, 2.2f, std::log2(std::max(unit_dev / 2.27f, 1e-3f)),
        // a11: uFrost, uFrostBlur, uFrostMix, uFrostEdge
        tint, std::max(0.0f, g.blur) / unit_css, 1.0f, 1.0f,
        // a12: uSaturation, uBendCurve, uEdgeBand, uReach
        std::max(0.0f, g.saturation), std::max(0.05f, g.bend_curve), 0.35f, reached / unit_css,
        // a13: uMirror
        clamp01(kMirrorLine) * mirror, kMirrorBand * mirror, deep, clamp01(kMirrorDim),
        // a14: uSeen
        kMirrorNear / shares, kMirrorMid / shares, kMirrorFar / shares, kMirrorGain,
        // a15: uBounce, uFall, uSoft
        kMirrorBounce, clamp01(kMirrorTint) * clear, kMirrorFall, kMirrorSoft * reached / unit_css,
        // a16: uUnder, crop size
        kMirrorUnder, kMirrorUnderFull, float(sw), float(sh),
        // a17: tint colour, auto
        float(g.tint_color.r) / 255.0f, float(g.tint_color.g) / 255.0f,
        float(g.tint_color.b) / 255.0f, auto_tint ? 1.0f : 0.0f,
        // a18: crop origin (logical), scale
        crop_x, crop_y, scale, 0.0f,
        // a19: quad size (device), mask top / bottom
        (quad.x1 - quad.x0) * scale, (quad.y1 - quad.y0) * scale, op.mask_top, op.mask_bottom,
        // a20: surface the glass lies on (nearest painted ancestor), opacity
        float(op.surface.r) / 255.0f, float(op.surface.g) / 255.0f,
        float(op.surface.b) / 255.0f, std::clamp(g.opacity, 0.0f, 1.0f),
    };
    m_queue.WriteBuffer(m_effect_params, glass_slot, glass_values, sizeof(glass_values));

    wgpu::BindGroupEntry entries[3]{};
    entries[0].binding = 0;
    entries[0].buffer = m_effect_params;
    entries[0].offset = slot;
    entries[0].size = 80;
    entries[1].binding = 1;
    entries[1].textureView = backdrop.view;
    entries[2].binding = 2;
    entries[2].sampler = backdrop.sampler;
    wgpu::BindGroupDescriptor bg_desc{};
    bg_desc.label = "bamboo glass base bg";
    bg_desc.layout = m_composite_layout;
    bg_desc.entryCount = 3;
    bg_desc.entries = entries;
    const wgpu::BindGroup bg = m_device.CreateBindGroup(&bg_desc);

    wgpu::BindGroupEntry glass_entry{};
    glass_entry.binding = 0;
    glass_entry.buffer = m_effect_params;
    glass_entry.offset = glass_slot;
    glass_entry.size = kParamsBytes;
    wgpu::BindGroupDescriptor glass_desc{};
    glass_desc.label = "bamboo glass params bg";
    glass_desc.layout = m_glass_layout;
    glass_desc.entryCount = 1;
    glass_desc.entries = &glass_entry;
    const wgpu::BindGroup glass_bg = m_device.CreateBindGroup(&glass_desc);

    const auto begin = std::chrono::steady_clock::now();
    wgpu::RenderPassColorAttachment color{};
    color.view = m_effect_target ? m_effect_target : m_scene_view;
    color.loadOp = wgpu::LoadOp::Load;
    color.storeOp = wgpu::StoreOp::Store;
    wgpu::RenderPassDescriptor pass_desc{};
    pass_desc.colorAttachmentCount = 1;
    pass_desc.colorAttachments = &color;
    wgpu::RenderPassEncoder pass = encoder.BeginRenderPass(&pass_desc);
    pass.SetPipeline(m_glass_pipeline);
    pass.SetBindGroup(0, globals_bg);
    pass.SetBindGroup(1, bg);
    pass.SetBindGroup(2, glass_bg);
    pass.Draw(6);
    pass.End();

    ++bench::counters().blur_passes;
    bench::counters().blur_ms +=
        std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - begin)
            .count();
}

} // namespace bamboo::render