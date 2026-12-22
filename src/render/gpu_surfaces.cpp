// Custom GPU surfaces in the retained renderer: shader-surface offscreen
// rendering + compositing with Style (opacity, 2D/3D transform, clip,
// clip-path, rounded corners) and local damage. Canvas2D and Scene3D use the
// same barrier pipeline and target cache.

#include "renderer.hpp"

#include "assets/embedded_assets.hpp"
#include "gpu/bridge.hpp"

#include <bamboo/components/shader_surface/ShaderSurfaceApi.hpp>
#include <bamboo/components/scene3d/Scene3DApi.hpp>
#include <bamboo/scene3d/SceneRenderer.hpp>
#include <bamboo/core/bench.hpp>
#include <bamboo/core/log.hpp>
#include <bamboo/ui/clip_path.hpp>
#include <bamboo/ui/transform.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <string>

namespace bamboo::render {

namespace gpubridge = bamboo::gpu::bridge;

namespace {

constexpr uint64_t kSurfaceInstanceStride = sizeof(float) * 64; // 16 vec4 (matches WGSL SurfaceInstance)
constexpr float kOffscreenPointer = -10000.0f;
constexpr uint32_t kInitialSurfaceSlots = 64;
constexpr int kMaxSurfaceClipPolygonPoints = 6;
// SurfaceUniforms: 8 header floats + 4 theme colors + 16 param vec4 +
// pointer_smooth vec4 (zero padding; 92 floats = 368 bytes).
constexpr uint64_t kSurfaceUniformBytes = 368;
constexpr size_t kSurfaceUniformFloats =
    size_t(kSurfaceUniformBytes / sizeof(float));
constexpr const char* kCompositeVertexEntry = "vs_main";
constexpr const char* kCompositeFragmentEntry = "fs_main";

struct SurfaceInstanceGpu {
    float rect[4];
    float uv[4];
    float tint[4];
    float clip[4];
    float radius[4];
    float quad0[4];
    float quad1[4];
    float quadw[4];
    float xform[4];
    float cp_box[4];
    float cp_a[4];
    float cp_b[4];
    float cp_c[4];
    float cp_p0[4];
    float cp_p1[4];
    float cp_p2[4];
};

void write_cp_fields(SurfaceInstanceGpu& inst, const ClipPath& path, const Rect& node_box) {
    inst.cp_a[0] = 0.0f;
    if (!path.enabled()) return;
    const ResolvedClipPath cp = resolve_clip_path(path, node_box.w, node_box.h);
    inst.cp_box[0] = node_box.x;
    inst.cp_box[1] = node_box.y;
    inst.cp_box[2] = node_box.w;
    inst.cp_box[3] = node_box.h;
    switch (cp.kind) {
        case ClipPathKind::None:
            inst.cp_a[0] = 0.0f;
            break;
        case ClipPathKind::Inset:
            inst.cp_a[0] = 1.0f;
            inst.cp_b[1] = cp.inset[3];
            inst.cp_b[2] = cp.inset[0];
            inst.cp_b[3] = cp.inset[1];
            inst.cp_c[0] = cp.inset[2];
            break;
        case ClipPathKind::Circle:
            inst.cp_a[0] = 2.0f;
            inst.cp_a[1] = cp.cx;
            inst.cp_a[2] = cp.cy;
            inst.cp_a[3] = cp.rx;
            inst.cp_b[0] = cp.rx;
            break;
        case ClipPathKind::Ellipse:
            inst.cp_a[0] = 3.0f;
            inst.cp_a[1] = cp.cx;
            inst.cp_a[2] = cp.cy;
            inst.cp_a[3] = cp.rx;
            inst.cp_b[0] = cp.ry;
            break;
        case ClipPathKind::Polygon: {
            inst.cp_a[0] = 4.0f;
            const int count = std::min(cp.point_count, kMaxSurfaceClipPolygonPoints);
            inst.cp_c[1] = float(count);
            float flat[12]{};
            for (int i = 0; i < count; ++i) {
                flat[i * 2] = cp.points[i * 2];
                flat[i * 2 + 1] = cp.points[i * 2 + 1];
            }
            inst.cp_p0[0] = flat[0]; inst.cp_p0[1] = flat[1];
            inst.cp_p0[2] = flat[2]; inst.cp_p0[3] = flat[3];
            inst.cp_p1[0] = flat[4]; inst.cp_p1[1] = flat[5];
            inst.cp_p1[2] = flat[6]; inst.cp_p1[3] = flat[7];
            inst.cp_p2[0] = flat[8]; inst.cp_p2[1] = flat[9];
            inst.cp_p2[2] = flat[10]; inst.cp_p2[3] = flat[11];
            break;
        }
    }
}

bool project_surface_quad(float q0[4], float q1[4], float qw[4], const Rect& r,
                          const Mat4& m) {
    const float xs[4] = {r.x, r.x + r.w, r.x + r.w, r.x};
    const float ys[4] = {r.y, r.y, r.y + r.h, r.y + r.h};
    float px[4], py[4], pw[4];
    for (int i = 0; i < 4; ++i) {
        const Point3 p = transform_point(m, xs[i], ys[i], 0.0f);
        if (p.w <= 0.0001f) return false;
        const float inv = 1.0f / p.w;
        px[i] = p.x * inv;
        py[i] = p.y * inv;
        pw[i] = p.w;
    }
    q0[0] = px[0]; q0[1] = py[0]; q0[2] = px[1]; q0[3] = py[1];
    q1[0] = px[2]; q1[1] = py[2]; q1[2] = px[3]; q1[3] = py[3];
    qw[0] = pw[0]; qw[1] = pw[1]; qw[2] = pw[2]; qw[3] = pw[3];
    return true;
}

void color_to_vec4(Color c, float out[4]) {
    out[0] = float(c.r) / 255.0f;
    out[1] = float(c.g) / 255.0f;
    out[2] = float(c.b) / 255.0f;
    out[3] = float(c.a) / 255.0f;
}

uint64_t params_signature(const shadersurface::ShaderSurfaceState& state) {
    uint64_t h = 1469598103934665603ull;
    auto mix = [&](uint64_t v) {
        h ^= v + 0x9e3779b97f4a7c15ull + (h << 6) + (h >> 2);
    };
    mix(state.manifest_hash());
    mix(uint64_t(std::lround(state.resolution_scale() * 1000.0f)));
    for (const auto& slot : state.params()) {
        for (float f : slot) {
            uint32_t bits = 0;
            std::memcpy(&bits, &f, sizeof(bits));
            mix(bits);
        }
    }
    return h;
}

} // namespace

void Renderer::ensure_custom_surface_pipelines() {
    if (m_custom_surface_ready) return;
    if (!m_gpu || !m_gpu_pipelines) return;

    bamboo::gpu::ShaderDesc sd;
    sd.label = "bamboo surface composite";
    sd.wgsl = std::string(assets::builtin_surface_wgsl());
    m_surface_composite_shader = m_gpu->compile_shader(sd);
    if (!m_surface_composite_shader.valid()) {
        static bool logged = false;
        if (!logged) {
            logged = true;
            BAMBOO_ERROR("renderer: surface composite WGSL failed: %s",
                         m_surface_composite_shader.diagnostics().c_str());
        }
        return;
    }

    bamboo::gpu::BindGroupLayoutDesc ld;
    ld.label = "bamboo surface composite layout";
    ld.entries = {
        {0, bamboo::gpu::ShaderStage::Vertex | bamboo::gpu::ShaderStage::Fragment,
         bamboo::gpu::BindGroupLayoutEntry::Kind::UniformBuffer, 16, false, true},
        {1, bamboo::gpu::ShaderStage::Vertex | bamboo::gpu::ShaderStage::Fragment,
         bamboo::gpu::BindGroupLayoutEntry::Kind::StorageBuffer, 0, false, true},
        {2, bamboo::gpu::ShaderStage::Fragment,
         bamboo::gpu::BindGroupLayoutEntry::Kind::Texture, 0, false, true},
        {3, bamboo::gpu::ShaderStage::Fragment,
         bamboo::gpu::BindGroupLayoutEntry::Kind::Sampler, 0, false, true},
    };
    m_surface_composite_layout = m_gpu->create_bind_group_layout(ld);
    if (!m_surface_composite_layout.valid()) return;

    bamboo::gpu::PipelineDesc pd;
    pd.label = "bamboo surface composite pipeline";
    pd.shader = m_surface_composite_shader;
    pd.vertex_entry = kCompositeVertexEntry;
    pd.fragment_entry = kCompositeFragmentEntry;
    pd.layouts = {m_surface_composite_layout};
    pd.color_format = m_gpu->surface_format();
    pd.blend = bamboo::gpu::BlendMode::Premultiplied;
    m_surface_composite_pipeline = m_gpu_pipelines->get_or_create(pd);
    if (!m_surface_composite_pipeline.valid()) {
        BAMBOO_ERROR("renderer: surface composite pipeline failed: %s",
                     m_surface_composite_pipeline.diagnostics().c_str());
        return;
    }

    bamboo::gpu::SamplerDesc samp;
    samp.min_filter = bamboo::gpu::FilterMode::Linear;
    samp.mag_filter = bamboo::gpu::FilterMode::Linear;
    samp.address_u = bamboo::gpu::AddressMode::ClampToEdge;
    samp.address_v = bamboo::gpu::AddressMode::ClampToEdge;
    samp.label = "bamboo surface sampler";
    m_surface_sampler = m_gpu->create_sampler(samp);

    bamboo::gpu::TextureDesc wd;
    wd.width = 1;
    wd.height = 1;
    wd.format = bamboo::gpu::TextureFormat::RGBA8Unorm;
    wd.usage = bamboo::gpu::TextureUsage::TextureBinding | bamboo::gpu::TextureUsage::CopyDst;
    wd.label = "bamboo surface white";
    m_surface_white_texture = m_gpu->create_texture(wd);
    if (m_surface_white_texture.valid()) {
        const std::array<uint8_t, 4> white{255, 255, 255, 255};
        m_gpu->write_texture(m_surface_white_texture, white, 4, 1, 1);
        m_surface_white_view = m_gpu->create_view(m_surface_white_texture);
    }

    bamboo::gpu::BufferDesc bd;
    bd.size = uint64_t(kInitialSurfaceSlots) * kSurfaceInstanceStride;
    bd.usage = bamboo::gpu::BufferUsage::Storage | bamboo::gpu::BufferUsage::CopyDst;
    bd.label = "bamboo surface instances";
    m_surface_instances = m_gpu->create_buffer(bd);
    m_surface_instance_capacity = bd.size;

    bamboo::gpu::BindGroupLayoutDesc sld;
    sld.label = "bamboo shader surface layout";
    sld.entries = {
        {0, bamboo::gpu::ShaderStage::Vertex | bamboo::gpu::ShaderStage::Fragment,
         bamboo::gpu::BindGroupLayoutEntry::Kind::UniformBuffer, kSurfaceUniformBytes,
         false, true},
        {1, bamboo::gpu::ShaderStage::Fragment,
         bamboo::gpu::BindGroupLayoutEntry::Kind::Texture, 0, false, true},
        {2, bamboo::gpu::ShaderStage::Fragment,
         bamboo::gpu::BindGroupLayoutEntry::Kind::Sampler, 0, false, true},
    };
    m_shader_surface_layout = m_gpu->create_bind_group_layout(sld);

    m_custom_surface_ready = m_surface_composite_pipeline.valid() &&
                             m_surface_instances.valid() && m_surface_sampler.valid() &&
                             m_shader_surface_layout.valid();
}

void Renderer::begin_custom_surface_frame() {
    ++m_surface_frame;
    m_surface_instance_slots = 0;
}

void Renderer::end_custom_surface_frame() {
    // Keep recently used targets (static surfaces stay cached across partial
    // frames); bounded cleanup avoids unbounded texture growth on churn.
    if (m_custom_targets.empty()) return;
    const bool heavy = m_custom_targets.size() > 48;
    for (auto it = m_custom_targets.begin(); it != m_custom_targets.end();) {
        const bool stale = heavy ? (it->second.last_used_frame != m_surface_frame)
                                 : (m_surface_frame > 120 &&
                                    it->second.last_used_frame + 120 < m_surface_frame);
        if (stale) {
            it = m_custom_targets.erase(it);
        } else {
            ++it;
        }
    }
}

void Renderer::execute_custom_surface_op(const BlurOp& op, wgpu::CommandEncoder& encoder,
                                         const wgpu::BindGroup& globals_bg, float scale) {
    (void)globals_bg;
    ensure_custom_surface_pipelines();
    if (!m_custom_surface_ready || !op.custom_source) return;
    const CustomPaintSource* source = op.custom_source;
    const Rect box{op.node[0], op.node[1], op.node[2], op.node[3]};
    if (box.w <= 0.0f || box.h <= 0.0f) return;

    uint32_t target_w = 0;
    uint32_t target_h = 0;
    std::string key;
    CustomSurfaceTarget* entry_ptr = nullptr;

    if (source->kind() == CustomPaintKind::ShaderSurface) {
        const auto& ss = static_cast<const shadersurface::ShaderSurfaceState&>(*source);
        const shadersurface::ShaderSurfaceManifest* manifest = ss.manifest();
        if (!manifest) return;
        const float resolution_scale = ss.resolution_scale();
        target_w = uint32_t(std::lround(box.w * scale * resolution_scale));
        target_h = uint32_t(std::lround(box.h * scale * resolution_scale));
        const uint32_t max_dim = m_gpu->limits().max_offscreen_dimension;
        target_w = std::clamp(target_w, 1u, max_dim);
        target_h = std::clamp(target_h, 1u, max_dim);
        const uint64_t psig = params_signature(ss);
        key = "ss:" + manifest->id + ":" + std::to_string(manifest->asset_hash) + ":" +
              std::to_string(target_w) + "x" + std::to_string(target_h) + ":" +
              std::to_string(psig) + ":" + ss.texture_path() + ":" +
              std::to_string(op.node_id);
        auto& entry = m_custom_targets[key];
        entry.last_used_frame = m_surface_frame;
        entry_ptr = &entry;

        if (!entry.texture.valid() || entry.width != target_w || entry.height != target_h) {
            bamboo::gpu::TextureDesc td;
            td.width = target_w;
            td.height = target_h;
            td.format = bamboo::gpu::TextureFormat::RGBA8Unorm;
            td.usage = bamboo::gpu::TextureUsage::RenderAttachment |
                       bamboo::gpu::TextureUsage::TextureBinding |
                       bamboo::gpu::TextureUsage::CopySrc;
            td.label = "bamboo shader surface target";
            entry.texture = m_gpu->create_texture(td);
            if (!entry.texture.valid()) {
                entry.failed = true;
                return;
            }
            entry.view = m_gpu->create_view(entry.texture);
            entry.raw_texture = gpubridge::texture(entry.texture);
            entry.raw_view = gpubridge::view(entry.view);
            entry.width = target_w;
            entry.height = target_h;
            entry.composite_bg = wgpu::BindGroup();
            entry.composite_bg_generation = 0;
        }

        if (!entry.shader_module.valid() && !entry.failed) {
            bamboo::gpu::ShaderDesc sd;
            sd.label = "surface:" + manifest->id;
            sd.wgsl = manifest->wgsl;
            entry.shader_module = m_gpu->compile_shader(sd);
            if (!entry.shader_module.valid()) {
                entry.failed = true;
                if (!entry.logged_error) {
                    entry.logged_error = true;
                    BAMBOO_ERROR("shader_surface '%s' WGSL error:\n%s", manifest->id.c_str(),
                                 entry.shader_module.diagnostics().c_str());
                }
            } else {
                bamboo::gpu::PipelineDesc pd;
                pd.label = "surface:" + manifest->id;
                pd.shader = entry.shader_module;
                pd.vertex_entry = manifest->vertex_entry;
                pd.fragment_entry = manifest->fragment_entry;
                pd.layouts = {m_shader_surface_layout};
                pd.color_format = bamboo::gpu::TextureFormat::RGBA8Unorm;
                pd.blend = bamboo::gpu::BlendMode::None;
                entry.pipeline = m_gpu_pipelines->get_or_create(pd);
                if (!entry.pipeline.valid()) {
                    entry.failed = true;
                    if (!entry.logged_error) {
                        entry.logged_error = true;
                        BAMBOO_ERROR("shader_surface '%s' pipeline error: %s",
                                     manifest->id.c_str(), entry.pipeline.diagnostics().c_str());
                    }
                }
            }
        }

        if (manifest->pointer_interaction || ss.uses_pointer()) {
            const bool inside = op.custom_pointer.inside;
            const float inv_w = 1.0f / std::max(1.0f, box.w);
            const float inv_h = 1.0f / std::max(1.0f, box.h);
            const float tx = inside ? std::clamp((op.custom_pointer.x - box.x) * inv_w, 0.0f, 1.0f)
                                    : entry.pointer_x;
            const float ty = inside ? std::clamp((op.custom_pointer.y - box.y) * inv_h, 0.0f, 1.0f)
                                    : entry.pointer_y;
            double dt = op.custom_time - entry.pointer_last_time;
            dt = std::clamp(dt, 0.0, 0.05);
            if (!entry.pointer_initialized) {
                entry.pointer_x = tx;
                entry.pointer_y = ty;
                entry.pointer_initialized = true;
                dt = 0.0;
            }
            if (inside && dt > 0.0 && manifest->pointer_ease > 0.0f) {
                const float k = float(1.0 - std::exp(-dt / double(manifest->pointer_ease)));
                entry.pointer_x += (tx - entry.pointer_x) * k;
                entry.pointer_y += (ty - entry.pointer_y) * k;
            } else if (inside && manifest->pointer_ease <= 0.0f) {
                entry.pointer_x = tx;
                entry.pointer_y = ty;
            }
            const float target = inside ? 1.0f : 0.0f;
            float ease = inside ? manifest->pointer_enter_ease : manifest->pointer_leave_ease;
            if (ease <= 0.0f) ease = manifest->pointer_ease;
            if (dt > 0.0 && ease > 0.0f) {
                const float k = float(1.0 - std::exp(-dt / double(ease)));
                entry.pointer_presence += (target - entry.pointer_presence) * k;
            } else if (ease <= 0.0f) {
                entry.pointer_presence = target;
            }
            entry.pointer_last_time = op.custom_time;
        }

        wgpu::RenderPassColorAttachment color{};
        color.view = entry.raw_view;
        color.loadOp = wgpu::LoadOp::Clear;
        color.storeOp = wgpu::StoreOp::Store;
        if (entry.failed) {
            color.clearValue = {float(op.custom_error_color.r) / 255.0f,
                                float(op.custom_error_color.g) / 255.0f,
                                float(op.custom_error_color.b) / 255.0f, 0.55f};
        } else {
            color.clearValue = {0.0f, 0.0f, 0.0f, 0.0f};
        }
        wgpu::RenderPassDescriptor rp{};
        rp.colorAttachmentCount = 1;
        rp.colorAttachments = &color;
        wgpu::RenderPassEncoder pass = encoder.BeginRenderPass(&rp);
        if (!entry.failed) {
            if (!entry.uniform_buffer.valid()) {
                bamboo::gpu::BufferDesc ud;
                ud.size = kSurfaceUniformBytes;
                ud.usage = bamboo::gpu::BufferUsage::Uniform | bamboo::gpu::BufferUsage::CopyDst;
                ud.label = "bamboo surface uniform";
                entry.uniform_buffer = m_gpu->create_buffer(ud);
            }
            if (entry.uniform_buffer.valid()) {
                wgpu::TextureView tex_view = gpubridge::view(m_surface_white_view);
                if (!ss.texture_path().empty()) {
                    const ImageCache::Entry* img = m_image_cache.ensure(ss.texture_path());
                    const ImageCache::Frame* img_frame =
                        img ? m_image_cache.frame(*img, op.custom_time) : nullptr;
                    if (img_frame && img_frame->view) {
                        tex_view = img_frame->view;
                        if (img->animated()) {
                            m_next_animation_time =
                                std::min(m_next_animation_time,
                                         m_image_cache.next_frame_time(*img, op.custom_time));
                        }
                    }
                }
                if (!entry.uniform_bg || entry.uniform_bound_view.Get() != tex_view.Get()) {
                    wgpu::BindGroupEntry entries[3]{};
                    entries[0].binding = 0;
                    entries[0].buffer = gpubridge::buffer(entry.uniform_buffer);
                    entries[0].size = kSurfaceUniformBytes;
                    entries[1].binding = 1;
                    entries[1].textureView = tex_view;
                    entries[2].binding = 2;
                    entries[2].sampler = gpubridge::sampler(m_surface_sampler);
                    wgpu::BindGroupDescriptor bgd{};
                    bgd.label = "bamboo shader surface bg";
                    bgd.layout = gpubridge::layout(m_shader_surface_layout);
                    bgd.entryCount = 3;
                    bgd.entries = entries;
                    entry.uniform_bg = m_device.CreateBindGroup(&bgd);
                    entry.uniform_bound_view = tex_view;
                }
            }
            if (entry.uniform_buffer.valid() && bool(entry.uniform_bg)) {
                std::array<float, kSurfaceUniformFloats> data{};
                data[0] = float(target_w);
                data[1] = float(target_h);
                data[2] = box.w;
                data[3] = box.h;
                data[4] = float(op.custom_time);
                data[5] = scale;
                if (op.custom_pointer.inside) {
                    data[6] = op.custom_pointer.x - box.x;
                    data[7] = op.custom_pointer.y - box.y;
                } else {
                    data[6] = kOffscreenPointer;
                    data[7] = kOffscreenPointer;
                }
                for (int i = 0; i < 4; ++i) color_to_vec4(op.custom_theme[i], &data[8 + i * 4]);
                const auto& params = ss.params();
                for (int s = 0; s < shadersurface::kSurfaceParamSlots; ++s) {
                    for (int c = 0; c < 4; ++c) data[24 + s * 4 + c] = params[s][c];
                }
                data[24 + shadersurface::kSurfaceParamSlots * 4 + 0] = entry.pointer_x;
                data[24 + shadersurface::kSurfaceParamSlots * 4 + 1] = entry.pointer_y;
                data[24 + shadersurface::kSurfaceParamSlots * 4 + 2] = entry.pointer_presence;
                data[24 + shadersurface::kSurfaceParamSlots * 4 + 3] =
                    op.custom_pointer.inside ? 1.0f : 0.0f;
                const auto bytes = std::span<const uint8_t>(
                    reinterpret_cast<const uint8_t*>(data.data()), data.size() * sizeof(float));
                m_gpu->write_buffer(entry.uniform_buffer, 0, bytes);
                pass.SetPipeline(gpubridge::pipeline(entry.pipeline));
                pass.SetBindGroup(0, entry.uniform_bg);
                pass.Draw(3);
                ++bench::counters().draw_calls;
            }
        }
        pass.End();
    } else if (source->kind() == CustomPaintKind::Scene3D) {
        const auto& sc = static_cast<const scene3d::Scene3DState&>(*source);
        if (!sc.has_scene()) return;
        const float resolution_scale = sc.resolution_scale();
        target_w = uint32_t(std::lround(box.w * scale * resolution_scale));
        target_h = uint32_t(std::lround(box.h * scale * resolution_scale));
        const uint32_t max_dim = m_gpu->limits().max_offscreen_dimension;
        target_w = std::clamp(target_w, 1u, max_dim);
        target_h = std::clamp(target_h, 1u, max_dim);
        key = "s3d:" + sc.preset() + ":" + std::to_string(sc.content_signature(0.0)) + ":" +
              std::to_string(target_w) + "x" + std::to_string(target_h) + ":" +
              std::to_string(op.node_id);
        auto& entry = m_custom_targets[key];
        entry.last_used_frame = m_surface_frame;
        entry_ptr = &entry;
        if (!entry.scene_target.valid() || entry.width != target_w ||
            entry.height != target_h) {
            entry.scene_target = m_gpu->create_offscreen_target(
                target_w, target_h, bamboo::gpu::TextureFormat::RGBA8Unorm, true);
            if (!entry.scene_target.valid()) {
                entry.failed = true;
                return;
            }
            entry.scene_color_view = entry.scene_target.color_view();
            entry.scene_raw_view = gpubridge::view(entry.scene_color_view);
            entry.raw_view = entry.scene_raw_view;
            entry.width = target_w;
            entry.height = target_h;
            entry.composite_bg = wgpu::BindGroup();
            entry.composite_bg_generation = 0;
            entry.failed = false;
        }
        if (!m_scene_renderer) m_scene_renderer = std::make_shared<scene3d::SceneRenderer>();
        bool ok = !entry.failed;
        if (ok) {
            std::string err;
            ok = m_scene_renderer->render(*m_gpu, entry.scene_target, sc.scene(),
                                          float(op.custom_time + sc.time_offset()), &err);
            if (!ok) {
                entry.failed = true;
                if (!entry.logged_error) {
                    entry.logged_error = true;
                    BAMBOO_ERROR("scene3d '%s': %s", sc.preset().c_str(), err.c_str());
                }
            }
        }
        if (!ok) {
            wgpu::RenderPassColorAttachment color{};
            color.view = entry.scene_raw_view;
            color.loadOp = wgpu::LoadOp::Clear;
            color.storeOp = wgpu::StoreOp::Store;
            color.clearValue = {float(op.custom_error_color.r) / 255.0f,
                                float(op.custom_error_color.g) / 255.0f,
                                float(op.custom_error_color.b) / 255.0f, 0.55f};
            wgpu::RenderPassDescriptor rp{};
            rp.colorAttachmentCount = 1;
            rp.colorAttachments = &color;
            wgpu::RenderPassEncoder pass = encoder.BeginRenderPass(&rp);
            pass.End();
        }
    } else {
        return;
    }

    CustomSurfaceTarget& entry = *entry_ptr;
    if (!m_effect_target) return;
    if (!m_surface_instances.valid()) return;

    // Allocate a slot in the shared surface instance storage buffer.
    if (m_surface_instance_slots * kSurfaceInstanceStride >= m_surface_instance_capacity) {
        const uint64_t new_slots = std::max<uint64_t>(kInitialSurfaceSlots,
                                                      m_surface_instance_slots * 2);
        bamboo::gpu::BufferDesc bd;
        bd.size = new_slots * kSurfaceInstanceStride;
        bd.usage = bamboo::gpu::BufferUsage::Storage | bamboo::gpu::BufferUsage::CopyDst;
        bd.label = "bamboo surface instances";
        bamboo::gpu::Buffer grown = m_gpu->create_buffer(bd);
        if (!grown.valid()) return;
        m_surface_instances = grown;
        m_surface_instance_capacity = bd.size;
        ++m_surface_instance_generation;
    }
    const uint32_t slot = m_surface_instance_slots++;
    SurfaceInstanceGpu inst{};
    inst.rect[0] = box.x;
    inst.rect[1] = box.y;
    inst.rect[2] = box.w;
    inst.rect[3] = box.h;
    inst.uv[0] = 0.0f; inst.uv[1] = 0.0f; inst.uv[2] = 1.0f; inst.uv[3] = 1.0f;
    inst.tint[0] = 1.0f; inst.tint[1] = 1.0f; inst.tint[2] = 1.0f;
    inst.tint[3] = op.custom_opacity;
    inst.clip[0] = op.clip[0]; inst.clip[1] = op.clip[1];
    inst.clip[2] = op.clip[2]; inst.clip[3] = op.clip[3];
    for (int i = 0; i < 4; ++i) inst.radius[i] = op.radius[i];
    inst.xform[0] = 0.0f;
    inst.xform[1] = 0.0f;
    if (op.custom_source && op.custom_source->kind() == CustomPaintKind::ShaderSurface) {
        const auto& sstate = static_cast<const shadersurface::ShaderSurfaceState&>(*op.custom_source);
        if (sstate.manifest() && sstate.manifest()->premultiplied) inst.xform[1] = 1.0f;
    }
    if (op.custom_has_xform) {
        if (project_surface_quad(inst.quad0, inst.quad1, inst.quadw, box, op.custom_xform)) {
            inst.xform[0] = 1.0f;
        }
    }
    write_cp_fields(inst, op.custom_clip_path, box);
    const auto bytes = std::span<const uint8_t>(
        reinterpret_cast<const uint8_t*>(&inst), sizeof(inst));
    m_gpu->write_buffer(m_surface_instances, uint64_t(slot) * kSurfaceInstanceStride, bytes);

    if (!entry.composite_bg || entry.composite_bg_generation != m_surface_instance_generation) {
        wgpu::BindGroupEntry entries[4]{};
        entries[0].binding = 0;
        entries[0].buffer = m_uniform;
        entries[0].size = 16;
        entries[1].binding = 1;
        entries[1].buffer = gpubridge::buffer(m_surface_instances);
        entries[1].size = m_surface_instance_capacity;
        entries[2].binding = 2;
        entries[2].textureView = entry.raw_view;
        entries[3].binding = 3;
        entries[3].sampler = gpubridge::sampler(m_surface_sampler);
        wgpu::BindGroupDescriptor bgd{};
        bgd.label = "bamboo surface composite bg";
        bgd.layout = gpubridge::layout(m_surface_composite_layout);
        bgd.entryCount = 4;
        bgd.entries = entries;
        entry.composite_bg = m_device.CreateBindGroup(&bgd);
        entry.composite_bg_generation = m_surface_instance_generation;
    }
    if (!entry.composite_bg) return;

    wgpu::RenderPassColorAttachment color{};
    color.view = m_effect_target;
    color.loadOp = wgpu::LoadOp::Load;
    color.storeOp = wgpu::StoreOp::Store;
    wgpu::RenderPassDescriptor rp{};
    rp.colorAttachmentCount = 1;
    rp.colorAttachments = &color;
    wgpu::RenderPassEncoder pass = encoder.BeginRenderPass(&rp);
    if (m_partial) {
        const Rect vis = op.rect[2] > 0.0f
                             ? Rect{op.rect[0], op.rect[1], op.rect[2], op.rect[3]}
                             : box;
        const int64_t sx = std::max<int64_t>(0, int64_t(std::floor(vis.x * scale)));
        const int64_t sy = std::max<int64_t>(0, int64_t(std::floor(vis.y * scale)));
        const int64_t ex = std::min<int64_t>(int64_t(m_target_w),
                                             int64_t(std::ceil((vis.x + vis.w) * scale)));
        const int64_t ey = std::min<int64_t>(int64_t(m_target_h),
                                             int64_t(std::ceil((vis.y + vis.h) * scale)));
        if (ex <= sx || ey <= sy) {
            pass.End();
            return;
        }
        pass.SetScissorRect(uint32_t(sx), uint32_t(sy), uint32_t(ex - sx), uint32_t(ey - sy));
    }
    pass.SetPipeline(gpubridge::pipeline(m_surface_composite_pipeline));
    pass.SetBindGroup(0, entry.composite_bg);
    pass.Draw(6, 1, 0, slot);
    pass.End();
    ++bench::counters().draw_calls;
}

} // namespace bamboo::render
