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

#include <bamboo/scene3d/SceneRenderer.hpp>
#include <bamboo/gpu/CommandEncoder.hpp>

#include <bamboo/core/bench.hpp>
#include <bamboo/gpu/PipelineCache.hpp>
#include <span>
#include <bamboo/core/log.hpp>

#include "assets/embedded_assets.hpp"

#include <algorithm>
#include <array>
#include <cstring>
#include <string>
#include <unordered_map>
#include <vector>

namespace bamboo::scene3d {

namespace {

constexpr uint64_t kGlobalsBytes = 512;
constexpr uint64_t kObjectBytes = 176; // 11 vec4
constexpr uint32_t kInitialObjectSlots = 64;
constexpr int kMaxLights = 8;
constexpr const char* kVertexEntry = "vs_main";
constexpr const char* kLitFragmentEntry = "fs_lit_entry";
constexpr const char* kUnlitFragmentEntry = "fs_unlit_entry";
constexpr const char* kCustomFragmentEntry = "fs_main";

uint64_t hash_text(std::string_view text, uint64_t seed = 1469598103934665603ull) {
    uint64_t h = seed;
    for (const unsigned char c : text) {
        h ^= uint64_t(c);
        h *= 1099511628211ull;
    }
    return h;
}

struct GpuMesh {
    std::shared_ptr<const MeshData> keepalive{};
    gpu::Buffer vertex_buffer{};
    gpu::Buffer index_buffer{};
    uint32_t index_count = 0;
};

struct DrawCall {
    uint32_t first_instance = 0;
    uint32_t instance_count = 1;
    const GpuMesh* mesh = nullptr;
    gpu::Pipeline pipeline{};
};

void append_float(std::vector<uint8_t>& out, float v) {
    const size_t offset = out.size();
    out.resize(offset + sizeof(float));
    std::memcpy(out.data() + offset, &v, sizeof(float));
}

void append_mat4(std::vector<uint8_t>& out, const Mat4& m) {
    const size_t offset = out.size();
    out.resize(offset + sizeof(float) * 16);
    std::memcpy(out.data() + offset, m.data(), sizeof(float) * 16);
}

void append_vec4(std::vector<uint8_t>& out, float x, float y, float z, float w) {
    append_float(out, x);
    append_float(out, y);
    append_float(out, z);
    append_float(out, w);
}

} // namespace

struct SceneRenderer::Impl {
    uint64_t device_id = 0;
    gpu::Device device{};
    std::shared_ptr<gpu::PipelineCache> pipelines{};
    gpu::BindGroupLayout bind_layout{};
    gpu::ShaderModule builtin_shader{};
    gpu::Buffer globals_buffer{};
    gpu::Buffer objects_buffer{};
    uint64_t objects_capacity = 0;
    uint64_t bind_generation = 1;
    gpu::BindGroup bind_group{};
    std::unordered_map<const MeshData*, GpuMesh> meshes;
    std::unordered_map<uint64_t, gpu::Pipeline> pipeline_cache;
    std::unordered_map<uint64_t, gpu::ShaderModule> custom_shaders;
    std::vector<uint8_t> objects_scratch;
    std::vector<DrawCall> draws;
    std::string diagnostics{};
    bool failed = false;

    void reset() {
        meshes.clear();
        pipeline_cache.clear();
        custom_shaders.clear();
        objects_scratch.clear();
        draws.clear();
        bind_group = gpu::BindGroup{};
        globals_buffer = gpu::Buffer{};
        objects_buffer = gpu::Buffer{};
        objects_capacity = 0;
        bind_layout = gpu::BindGroupLayout{};
        builtin_shader = gpu::ShaderModule{};
        pipelines.reset();
        bind_generation = 1;
        device_id = 0;
        device = gpu::Device{};
        diagnostics.clear();
        failed = false;
    }

    bool set_error(std::string message) {
        diagnostics = std::move(message);
        failed = true;
        BAMBOO_ERROR("scene3d: %s", diagnostics.c_str());
        return false;
    }

    bool ensure_device(const gpu::Device& dev) {
        if (!dev.valid()) return set_error("invalid GPU device");
        if (device_id == dev.id() && bind_layout.valid() && globals_buffer.valid() &&
            objects_buffer.valid() && bind_group.valid() && pipelines && builtin_shader.valid()) {
            return true;
        }
        reset();
        device = dev;
        device_id = dev.id();
        pipelines = dev.create_pipeline_cache();
        if (!pipelines) return set_error("pipeline cache creation failed");

        gpu::BindGroupLayoutDesc ld;
        ld.label = "scene3d layout";
        ld.entries = {
            {0, gpu::ShaderStage::Vertex | gpu::ShaderStage::Fragment,
             gpu::BindGroupLayoutEntry::Kind::UniformBuffer, kGlobalsBytes, false, true},
            {1, gpu::ShaderStage::Vertex | gpu::ShaderStage::Fragment,
             gpu::BindGroupLayoutEntry::Kind::StorageBuffer, 0, false, true},
        };
        bind_layout = dev.create_bind_group_layout(ld);
        if (!bind_layout.valid()) return set_error("bind group layout creation failed");

        gpu::ShaderDesc sd;
        sd.label = "scene3d standard";
        sd.wgsl = std::string(assets::builtin_scene3d_wgsl());
        builtin_shader = dev.compile_shader(sd);
        if (!builtin_shader.valid()) {
            return set_error("Scene3D standard WGSL failed: " + builtin_shader.diagnostics());
        }

        gpu::BufferDesc gb;
        gb.size = kGlobalsBytes;
        gb.usage = gpu::BufferUsage::Uniform | gpu::BufferUsage::CopyDst;
        gb.label = "scene3d globals";
        globals_buffer = dev.create_buffer(gb);
        if (!globals_buffer.valid()) return set_error("globals buffer creation failed");

        objects_capacity = uint64_t(kInitialObjectSlots) * kObjectBytes;
        gpu::BufferDesc ob;
        ob.size = objects_capacity;
        ob.usage = gpu::BufferUsage::Storage | gpu::BufferUsage::CopyDst;
        ob.label = "scene3d objects";
        objects_buffer = dev.create_buffer(ob);
        if (!objects_buffer.valid()) return set_error("objects buffer creation failed");
        return create_bind_group();
    }

    bool create_bind_group() {
        std::array<gpu::BindGroupEntry, 2> entries{};
        entries[0].binding = 0;
        entries[0].kind = gpu::BindGroupEntry::Kind::Buffer;
        entries[0].buffer = globals_buffer;
        entries[0].size = kGlobalsBytes;
        entries[1].binding = 1;
        entries[1].kind = gpu::BindGroupEntry::Kind::Buffer;
        entries[1].buffer = objects_buffer;
        entries[1].size = objects_capacity;
        bind_group = device.create_bind_group(bind_layout, entries);
        if (!bind_group.valid()) return set_error("bind group creation failed");
        ++bind_generation;
        return true;
    }

    const GpuMesh* ensure_mesh(const std::shared_ptr<const MeshData>& mesh) {
        if (!mesh || !mesh->valid()) return nullptr;
        const MeshData* key = mesh.get();
        auto found = meshes.find(key);
        if (found != meshes.end()) return &found->second;
        GpuMesh gm;
        gm.keepalive = mesh;
        gm.index_count = uint32_t(mesh->indices.size());
        gpu::BufferDesc vbd;
        vbd.size = mesh->vertices.size() * sizeof(Vertex);
        vbd.usage = gpu::BufferUsage::Vertex | gpu::BufferUsage::CopyDst;
        vbd.label = "scene3d mesh vertices";
        gm.vertex_buffer = device.create_buffer(vbd);
        if (!gm.vertex_buffer.valid()) return nullptr;
        const auto vb = std::span<const uint8_t>(
            reinterpret_cast<const uint8_t*>(mesh->vertices.data()), vbd.size);
        device.write_buffer(gm.vertex_buffer, 0, vb);

        gpu::BufferDesc ibd;
        ibd.size = mesh->indices.size() * sizeof(uint32_t);
        ibd.usage = gpu::BufferUsage::Index | gpu::BufferUsage::CopyDst;
        ibd.label = "scene3d mesh indices";
        gm.index_buffer = device.create_buffer(ibd);
        if (!gm.index_buffer.valid()) return nullptr;
        const auto ib = std::span<const uint8_t>(
            reinterpret_cast<const uint8_t*>(mesh->indices.data()), ibd.size);
        device.write_buffer(gm.index_buffer, 0, ib);
        auto [it, inserted] = meshes.emplace(key, std::move(gm));
        (void)inserted;
        return &it->second;
    }

    gpu::Pipeline get_pipeline(const Material& material) {
        std::string shader_src;
        std::string fragment_entry = kLitFragmentEntry;
        if (material.kind == MaterialKind::Custom) {
            shader_src = std::string(assets::builtin_scene3d_wgsl()) + "\n// custom fragment\n" +
                         material.fragment_wgsl;
            fragment_entry = kCustomFragmentEntry;
        } else if (material.kind == MaterialKind::Unlit) {
            fragment_entry = kUnlitFragmentEntry;
        }
        const uint64_t key = hash_text(std::to_string(int(material.kind)) + ":" + fragment_entry +
                                       ":" + shader_src);
        auto found = pipeline_cache.find(key);
        if (found != pipeline_cache.end()) return found->second;

        gpu::BindGroupLayout layouts[1] = {bind_layout};
        gpu::PipelineDesc pd;
        pd.label = material.kind == MaterialKind::Custom
                       ? "scene3d custom material"
                       : (material.kind == MaterialKind::Lit ? "scene3d lit" : "scene3d unlit");
        pd.vertex_entry = kVertexEntry;
        pd.fragment_entry = fragment_entry;
        pd.layouts.assign(layouts, layouts + 1);
        pd.color_format = gpu::TextureFormat::RGBA8Unorm;
        pd.blend = gpu::BlendMode::None;
        pd.topology = gpu::Topology::TriangleList;
        pd.cull_mode = gpu::CullMode::Back;
        pd.depth.enabled = true;
        pd.depth.write = true;
        pd.depth.compare = gpu::DepthCompare::Less;
        pd.depth.format = gpu::TextureFormat::Depth32Float;
        pd.vertex_layout.stride = sizeof(Vertex);
        pd.vertex_layout.attributes = {
            {0, gpu::VertexFormat::Float32x3, 0},
            {1, gpu::VertexFormat::Float32x3, 12},
            {2, gpu::VertexFormat::Float32x2, 24},
        };
        if (material.kind == MaterialKind::Custom) {
            auto custom = custom_shaders.find(key);
            if (custom == custom_shaders.end()) {
                gpu::ShaderDesc sd;
                sd.label = "scene3d custom material";
                sd.wgsl = shader_src;
                custom = custom_shaders.emplace(key, device.compile_shader(sd)).first;
            }
            if (!custom->second.valid()) {
                set_error("custom fragment WGSL failed: " + custom->second.diagnostics());
                gpu::Pipeline invalid;
                pipeline_cache.emplace(key, invalid);
                return invalid;
            }
            pd.shader = custom->second;
        } else {
            pd.shader = builtin_shader;
        }
        gpu::Pipeline pipeline = pipelines->get_or_create(pd);
        if (!pipeline.valid()) set_error("pipeline failed: " + pipeline.diagnostics());
        pipeline_cache.emplace(key, pipeline);
        return pipeline;
    }

    bool ensure_object_capacity(uint64_t needed, const std::span<const uint8_t>& bytes) {
        if (needed > objects_capacity) {
            uint64_t next = std::max<uint64_t>(objects_capacity, kInitialObjectSlots * kObjectBytes);
            while (next < needed) next *= 2;
            gpu::BufferDesc ob;
            ob.size = next;
            ob.usage = gpu::BufferUsage::Storage | gpu::BufferUsage::CopyDst;
            ob.label = "scene3d objects";
            gpu::Buffer grown = device.create_buffer(ob);
            if (!grown.valid()) return false;
            objects_buffer = grown;
            objects_capacity = next;
            if (!create_bind_group()) return false;
        }
        if (!bytes.empty()) device.write_buffer(objects_buffer, 0, bytes);
        return true;
    }
};

SceneRenderer::SceneRenderer() : m_impl(std::make_shared<Impl>()) {}
SceneRenderer::~SceneRenderer() = default;

const std::string& SceneRenderer::diagnostics() const { return m_impl->diagnostics; }
void SceneRenderer::reset() { m_impl->reset(); }

bool SceneRenderer::render(const gpu::Device& device, gpu::OffscreenTarget& target,
                           const Scene3D& scene, float time_seconds, std::string* error) {
    auto fail = [&](const std::string& message) {
        m_impl->diagnostics = message;
        m_impl->failed = true;
        if (error) *error = message;
        return false;
    };
    m_impl->failed = false;
    m_impl->diagnostics.clear();
    if (!target.valid() || !target.has_depth()) {
        return fail("scene3d: target must be a valid offscreen target with depth");
    }
    if (target.format() != gpu::TextureFormat::RGBA8Unorm) {
        return fail("scene3d: target color format must be RGBA8Unorm");
    }
    if (!m_impl->ensure_device(device)) {
        if (error) *error = m_impl->diagnostics;
        return false;
    }

    const float width = float(target.width());
    const float height = float(target.height());
    const float aspect = height > 0.0f ? width / height : 1.0f;
    const Mat4 view_proj = scene.camera.view_projection(aspect);

    // ── Globals (512 bytes) ────────────────────────────────────────────────
    std::array<float, kGlobalsBytes / sizeof(float)> globals{};
    std::memcpy(globals.data(), view_proj.data(), sizeof(float) * 16);
    globals[16] = scene.camera.position.x;
    globals[17] = scene.camera.position.y;
    globals[18] = scene.camera.position.z;
    globals[19] = 0.0f;
    globals[20] = width;
    globals[21] = height;
    globals[22] = time_seconds;
    globals[23] = 1.0f;
    globals[24] = float(scene.ambient.r) / 255.0f;
    globals[25] = float(scene.ambient.g) / 255.0f;
    globals[26] = float(scene.ambient.b) / 255.0f;
    globals[27] = scene.ambient_intensity;
    const int light_count = std::min<int>(int(scene.lights.size()), kMaxLights);
    globals[28] = float(light_count);
    for (int i = 0; i < light_count; ++i) {
        const Light& l = scene.lights[size_t(i)];
        float* out = &globals[32 + i * 12];
        if (l.type == LightType::Point) {
            out[0] = l.position.x; out[1] = l.position.y; out[2] = l.position.z; out[3] = 1.0f;
        } else {
            const Vec3 dir = l.direction.normalized();
            out[0] = dir.x; out[1] = dir.y; out[2] = dir.z; out[3] = 0.0f;
        }
        out[4] = float(l.color.r) / 255.0f;
        out[5] = float(l.color.g) / 255.0f;
        out[6] = float(l.color.b) / 255.0f;
        out[7] = l.intensity;
        out[8] = l.range;
    }
    {
        const auto bytes = std::span<const uint8_t>(
            reinterpret_cast<const uint8_t*>(globals.data()), kGlobalsBytes);
        device.write_buffer(m_impl->globals_buffer, 0, bytes);
    }

    // ── Object uniforms + draw list ────────────────────────────────────────
    m_impl->objects_scratch.clear();
    m_impl->draws.clear();
    uint32_t slot = 0;
    for (const SceneObject& obj : scene.objects) {
        const GpuMesh* mesh = m_impl->ensure_mesh(obj.mesh);
        if (!mesh) continue;
        gpu::Pipeline pipeline = m_impl->get_pipeline(obj.material);
        if (!pipeline.valid()) {
            if (error) *error = m_impl->diagnostics;
            return false;
        }
        const Mat4 base = obj.model_matrix(time_seconds);
        const size_t count = obj.instances.empty() ? 1 : obj.instances.size();
        const uint32_t first = slot;
        for (size_t i = 0; i < count; ++i) {
            const Mat4 model = obj.instances.empty() ? base : base * obj.instances[i];
            append_mat4(m_impl->objects_scratch, model);
            append_mat4(m_impl->objects_scratch, Mat4::normal_matrix(model));
            append_vec4(m_impl->objects_scratch, float(obj.material.color.r) / 255.0f,
                        float(obj.material.color.g) / 255.0f,
                        float(obj.material.color.b) / 255.0f,
                        float(obj.material.color.a) / 255.0f);
            append_vec4(m_impl->objects_scratch, obj.material.metallic, obj.material.roughness,
                        obj.material.emissive, obj.material.kind == MaterialKind::Unlit ? 1.0f : 0.0f);
            append_vec4(m_impl->objects_scratch, obj.params[0], obj.params[1], obj.params[2],
                        obj.params[3]);
            ++slot;
        }
        DrawCall draw;
        draw.first_instance = first;
        draw.instance_count = uint32_t(count);
        draw.mesh = mesh;
        draw.pipeline = pipeline;
        m_impl->draws.push_back(draw);
    }
    const auto object_bytes = std::span<const uint8_t>(
        m_impl->objects_scratch.data(), m_impl->objects_scratch.size());
    if (!m_impl->ensure_object_capacity(uint64_t(slot) * kObjectBytes, object_bytes)) {
        if (error) *error = m_impl->diagnostics.empty() ? "scene3d: object buffer failure" : m_impl->diagnostics;
        return false;
    }

    // ── Render pass ────────────────────────────────────────────────────────
    auto encoder = device.create_command_encoder();
    if (!encoder || !encoder->valid()) return fail("scene3d: command encoder failed");
    gpu::RenderPassDesc rp;
    rp.color_load = gpu::LoadOp::Clear;
    rp.clear = {float(scene.background.r) / 255.0f, float(scene.background.g) / 255.0f,
                float(scene.background.b) / 255.0f, float(scene.background.a) / 255.0f};
    rp.depth_load = gpu::LoadOp::Clear;
    rp.depth_clear = 1.0f;
    rp.has_depth = true;
    gpu::RenderPass pass = encoder->begin_render_pass(target, rp);
    pass.set_viewport(0.0f, 0.0f, width, height);
    for (const DrawCall& draw : m_impl->draws) {
        pass.set_pipeline(draw.pipeline);
        pass.set_bind_group(0, m_impl->bind_group);
        pass.set_vertex_buffer(0, draw.mesh->vertex_buffer);
        pass.set_index_buffer(draw.mesh->index_buffer);
        pass.draw_indexed(draw.mesh->index_count, draw.instance_count, 0, 0, draw.first_instance);
        ++bench::counters().draw_calls;
    }
    pass.end();
    device.submit(*encoder);
    return true;
}

} // namespace bamboo::scene3d
