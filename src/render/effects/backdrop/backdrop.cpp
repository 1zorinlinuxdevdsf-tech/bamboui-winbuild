#include "../../renderer.hpp"

#include "bamboo_shaders.hpp"

#include <bamboo/core/bench.hpp>

#include <algorithm>
#include <cmath>

namespace bamboo::render {

namespace {

constexpr uint32_t kBackdropSize = 2048;
constexpr uint32_t kBackdropLevels = 12; // log2(2048) + 1

} // namespace

void Renderer::init_backdrop(const wgpu::Device& device, wgpu::TextureFormat format) {
    if (m_backdrop_ready) return;

    wgpu::TextureDescriptor desc{};
    desc.label = "bamboo backdrop";
    desc.usage = wgpu::TextureUsage::TextureBinding | wgpu::TextureUsage::CopyDst |
                 wgpu::TextureUsage::RenderAttachment;
    desc.dimension = wgpu::TextureDimension::e2D;
    desc.size = {kBackdropSize, kBackdropSize, 1};
    desc.format = format;
    desc.mipLevelCount = kBackdropLevels;
    desc.sampleCount = 1;
    m_backdrop_tex = device.CreateTexture(&desc);
    if (!m_backdrop_tex) return;
    m_backdrop_view = m_backdrop_tex.CreateView();
    m_backdrop_level_views.clear();
    for (uint32_t level = 0; level < kBackdropLevels; ++level) {
        wgpu::TextureViewDescriptor vd{};
        vd.baseMipLevel = level;
        vd.mipLevelCount = 1;
        vd.dimension = wgpu::TextureViewDimension::e2D;
        m_backdrop_level_views.push_back(m_backdrop_tex.CreateView(&vd));
    }

    // Trilinear: the effect reads between levels exactly like WebGL's
    // LINEAR_MIPMAP_LINEAR textureLod.
    wgpu::SamplerDescriptor sd{};
    sd.label = "bamboo backdrop sampler";
    sd.addressModeU = wgpu::AddressMode::ClampToEdge;
    sd.addressModeV = wgpu::AddressMode::ClampToEdge;
    sd.addressModeW = wgpu::AddressMode::ClampToEdge;
    sd.magFilter = wgpu::FilterMode::Linear;
    sd.minFilter = wgpu::FilterMode::Linear;
    sd.mipmapFilter = wgpu::MipmapFilterMode::Linear;
    m_backdrop_sampler = device.CreateSampler(&sd);

    m_mip_shader = make_wgsl(device, kMipDownWGSL, "bamboo backdrop mips");
    wgpu::BindGroupLayoutEntry entries[2]{};
    entries[0].binding = 0;
    entries[0].visibility = wgpu::ShaderStage::Fragment;
    entries[0].texture.sampleType = wgpu::TextureSampleType::Float;
    entries[0].texture.viewDimension = wgpu::TextureViewDimension::e2D;
    entries[1].binding = 1;
    entries[1].visibility = wgpu::ShaderStage::Fragment;
    entries[1].sampler.type = wgpu::SamplerBindingType::Filtering;
    wgpu::BindGroupLayoutDescriptor ld{};
    ld.entryCount = 2;
    ld.entries = entries;
    m_mip_layout = device.CreateBindGroupLayout(&ld);
    wgpu::PipelineLayoutDescriptor pld{};
    pld.bindGroupLayoutCount = 1;
    pld.bindGroupLayouts = &m_mip_layout;
    m_mip_pipeline_layout = device.CreatePipelineLayout(&pld);

    wgpu::ColorTargetState target{};
    target.format = format;
    target.writeMask = wgpu::ColorWriteMask::All;
    wgpu::FragmentState fragment{};
    fragment.module = m_mip_shader;
    fragment.entryPoint = "fs_mip";
    fragment.targetCount = 1;
    fragment.targets = &target;
    wgpu::RenderPipelineDescriptor pd{};
    pd.label = "bamboo backdrop mip pipeline";
    pd.layout = m_mip_pipeline_layout;
    pd.vertex.module = m_mip_shader;
    pd.vertex.entryPoint = "vs_mip";
    pd.primitive.topology = wgpu::PrimitiveTopology::TriangleList;
    pd.multisample.count = 1;
    pd.fragment = &fragment;
    m_mip_pipeline = device.CreateRenderPipeline(&pd);
    m_backdrop_ready = bool(m_mip_pipeline) && bool(m_backdrop_sampler);
}

bool Renderer::capture_backdrop(wgpu::CommandEncoder& encoder, uint32_t x, uint32_t y,
                                uint32_t w, uint32_t h, float max_lod, BackdropCopy& out) {
    if (!m_backdrop_ready) init_backdrop(m_device, m_format);
    if (!m_backdrop_ready || !m_scene) return false;
    if (w == 0 || h == 0 || w > kBackdropSize || h > kBackdropSize) return false;
    if (x + w > m_scene_w || y + h > m_scene_h) return false;

    // Level 0: the region, copied to the texture's origin.
    wgpu::TexelCopyTextureInfo src{};
    src.texture = m_scene;
    src.origin = {x, y, 0};
    wgpu::TexelCopyTextureInfo dst{};
    dst.texture = m_backdrop_tex;
    dst.origin = {0, 0, 0};
    wgpu::Extent3D extent{w, h, 1};
    encoder.CopyTextureToTexture(&src, &dst, &extent);

    // Only the levels this read needs, and only while the region still
    // covers at least one texel.
    const uint32_t wanted = uint32_t(std::clamp(std::ceil(max_lod), 0.0f, float(kBackdropLevels - 1)));
    uint32_t levels = 1;
    for (uint32_t level = 1; level <= wanted; ++level) {
        const uint32_t lw = (w + (1u << level) - 1) >> level;
        const uint32_t lh = (h + (1u << level) - 1) >> level;
        const uint32_t size = kBackdropSize >> level;
        wgpu::BindGroupEntry be[2]{};
        be[0].binding = 0;
        be[0].textureView = m_backdrop_level_views[level - 1];
        be[1].binding = 1;
        be[1].sampler = m_backdrop_sampler;
        wgpu::BindGroupDescriptor bd{};
        bd.layout = m_mip_layout;
        bd.entryCount = 2;
        bd.entries = be;
        const wgpu::BindGroup bg = m_device.CreateBindGroup(&bd);

        wgpu::RenderPassColorAttachment color{};
        color.view = m_backdrop_level_views[level];
        color.loadOp = wgpu::LoadOp::Load;
        color.storeOp = wgpu::StoreOp::Store;
        wgpu::RenderPassDescriptor rp{};
        rp.colorAttachmentCount = 1;
        rp.colorAttachments = &color;
        wgpu::RenderPassEncoder pass = encoder.BeginRenderPass(&rp);
        // One texel of margin: the trilinear read at the region's edge blends
        // with its neighbour, which must be this frame's backdrop too.
        pass.SetScissorRect(0, 0, std::min(lw + 1, size), std::min(lh + 1, size));
        pass.SetPipeline(m_mip_pipeline);
        pass.SetBindGroup(0, bg);
        pass.Draw(3);
        pass.End();
        ++bench::counters().blur_passes;
        levels = level + 1;
        if (lw <= 1 && lh <= 1) break;
    }

    out.view = m_backdrop_view;
    out.sampler = m_backdrop_sampler;
    out.size = float(kBackdropSize);
    out.x = x;
    out.y = y;
    out.w = w;
    out.h = h;
    out.levels = levels;
    return true;
}

} // namespace bamboo::render
