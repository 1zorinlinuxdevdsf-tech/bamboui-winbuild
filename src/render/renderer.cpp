#include "renderer.hpp"

#include "bamboo_shaders.hpp"
#include "bamboo_shaders_spirv.hpp"

#include <bamboo/core/bench.hpp>
#include <bamboo/core/log.hpp>
#include <bamboo/ui/scroll.hpp>
#include <algorithm>
#include <functional>
#include <cstdio>
#include <array>
#include <chrono>
#include <cmath>
#include <cstring>
#include <map>
#include <utility>
#include <cstdlib>
#if defined(__GLIBC__)
#include <malloc.h>
#endif
#if defined(__linux__)
#include <sys/mman.h>
#endif
#include <unordered_map>

namespace bamboo::render {

namespace {

constexpr uint64_t kRectStride = sizeof(float) * 48; // 12 vec4
constexpr uint64_t kGlyphStride = sizeof(float) * 20; // 5 vec4
constexpr uint64_t kImageStride = sizeof(float) * 20; // 5 vec4

wgpu::ShaderStage stages(wgpu::ShaderStage a, wgpu::ShaderStage b) {
    return wgpu::ShaderStage(uint32_t(a) | uint32_t(b));
}

// SPIR-V was produced by Tint at build time, so startup pays neither WGSL
// parsing nor Tint validation here.
wgpu::ShaderModule make_spirv(wgpu::Device device, const uint8_t* code, size_t bytes,
                              const char* label) {
    wgpu::ShaderSourceSPIRV spirv{};
    spirv.code = reinterpret_cast<const uint32_t*>(code);
    spirv.codeSize = uint32_t(bytes / sizeof(uint32_t));

    wgpu::ShaderModuleDescriptor desc{};
    desc.nextInChain = &spirv;
    desc.label = label;
    return device.CreateShaderModule(&desc);
}

void write_color(float* out, Color c, float opacity) {
    const float a = (float(c.a) / 255.0f) * opacity;
    out[0] = (float(c.r) / 255.0f) * a;
    out[1] = (float(c.g) / 255.0f) * a;
    out[2] = (float(c.b) / 255.0f) * a;
    out[3] = a;
}

void write_clip(float* out, const Rect& clip, bool has_clip) {
    if (!has_clip) {
        out[0] = out[1] = out[2] = out[3] = 0.0f;
        return;
    }
    out[0] = clip.x;
    out[1] = clip.y;
    out[2] = clip.w;
    out[3] = clip.h;
}

inline uint64_t mix64(uint64_t v) {
    v ^= v >> 30;
    v *= 0xbf58476d1ce4e5b9ull;
    v ^= v >> 27;
    v *= 0x94d049bb133111ebull;
    v ^= v >> 31;
    return v;
}

inline uint32_t float_bits(float f) {
    uint32_t u;
    std::memcpy(&u, &f, sizeof(u));
    return u;
}

// Position term of the node hash: folded in by XOR so the paint-invariant
// part can be recovered (hash ^ pos_key) anywhere a snapshot entry is kept.
inline uint64_t pos_key(float x, float y, float scroll_x, float scroll_y) {
    return mix64(uint64_t(float_bits(x)) | (uint64_t(float_bits(y)) << 32)) ^
           mix64(uint64_t(float_bits(scroll_x)) | (uint64_t(float_bits(scroll_y)) << 32));
}

float snap_pixel(float value, float scale) {
    if (scale <= 0.0f) return value;
    return std::round(value * scale) / scale;
}

Rect intersect_rect(const Rect& a, const Rect& b) {
    const float x0 = std::max(a.x, b.x);
    const float y0 = std::max(a.y, b.y);
    const float x1 = std::min(a.x + a.w, b.x + b.w);
    const float y1 = std::min(a.y + a.h, b.y + b.h);
    return Rect{x0, y0, std::max(0.0f, x1 - x0), std::max(0.0f, y1 - y0)};
}

struct BezierPt {
    float x = 0.0f, y = 0.0f;
};

// Quadratic-bezier smoothing of a closed outline (Monaco/Innerta selection
// style): each sharp corner becomes a curve pulled within `radius` of the
// vertex. Vertex dedup mirrors the original selection code (0.1px on the
// input, exact on the smoothed outline) so near-duplicate corners do not
// deform the curve.
std::vector<BezierPt> bezier_outline(std::vector<BezierPt> verts, float radius) {
    {
        std::vector<BezierPt> cleaned;
        cleaned.reserve(verts.size());
        for (const auto& v : verts) {
            if (cleaned.empty()) { cleaned.push_back(v); continue; }
            float dx = cleaned.back().x - v.x, dy = cleaned.back().y - v.y;
            if (std::sqrt(dx * dx + dy * dy) > 0.1f) cleaned.push_back(v);
        }
        if (cleaned.size() > 1) {
            float dx = cleaned.back().x - cleaned.front().x;
            float dy = cleaned.back().y - cleaned.front().y;
            if (std::sqrt(dx * dx + dy * dy) <= 0.1f) cleaned.pop_back();
        }
        verts.swap(cleaned);
    }
    std::vector<BezierPt> poly;
    const size_t n = verts.size();
    if (n < 3) return poly;
    if (radius <= 0.0f) return verts;
    std::vector<BezierPt> startPoints(n), endPoints(n);
    for (size_t i = 0; i < n; ++i) {
        BezierPt v = verts[i];
        BezierPt prev = verts[(i + n - 1) % n];
        BezierPt next = verts[(i + 1) % n];
        float dx1 = prev.x - v.x, dy1 = prev.y - v.y;
        float len1 = std::sqrt(dx1 * dx1 + dy1 * dy1);
        float dx2 = next.x - v.x, dy2 = next.y - v.y;
        float len2 = std::sqrt(dx2 * dx2 + dy2 * dy2);
        float u1x = len1 > 0 ? dx1 / len1 : 0.0f;
        float u1y = len1 > 0 ? dy1 / len1 : 0.0f;
        float u2x = len2 > 0 ? dx2 / len2 : 0.0f;
        float u2y = len2 > 0 ? dy2 / len2 : 0.0f;
        float minLen = std::min(len1, len2);
        float limit = std::min(radius, minLen / 2.0f);
        startPoints[i] = {v.x + u1x * limit, v.y + u1y * limit};
        endPoints[i] = {v.x + u2x * limit, v.y + u2y * limit};
    }
    poly.reserve(n * 10);
    poly.push_back(endPoints[0]);
    auto addBezier = [&](BezierPt p0, BezierPt ctrl, BezierPt p1) {
        const int segs = 8;
        for (int s = 1; s <= segs; ++s) {
            float tt = float(s) / float(segs);
            float u = 1.0f - tt;
            float x = u * u * p0.x + 2.0f * u * tt * ctrl.x + tt * tt * p1.x;
            float y = u * u * p0.y + 2.0f * u * tt * ctrl.y + tt * tt * p1.y;
            poly.push_back({x, y});
        }
    };
    for (size_t i = 1; i < n; ++i) {
        poly.push_back(startPoints[i]);
        addBezier(startPoints[i], verts[i], endPoints[i]);
    }
    poly.push_back(startPoints[0]);
    addBezier(startPoints[0], verts[0], endPoints[0]);

    std::vector<BezierPt> cleaned;
    for (const auto& v : poly) {
        if (cleaned.empty()) { cleaned.push_back(v); continue; }
        float dx = cleaned.back().x - v.x, dy = cleaned.back().y - v.y;
        if (dx * dx + dy * dy > 1e-6f) cleaned.push_back(v);
    }
    if (cleaned.size() > 2) {
        float dx = cleaned.back().x - cleaned.front().x;
        float dy = cleaned.back().y - cleaned.front().y;
        if (dx * dx + dy * dy <= 1e-6f) cleaned.pop_back();
    }
    poly.swap(cleaned);
    return poly;
}

// Sutherland-Hodgman clip of a closed outline against an axis-aligned rect.
void clip_outline(std::vector<BezierPt>& poly, const Rect& clip) {
    if (poly.size() < 3) return;
    auto inside = [&](const BezierPt& pt, int edge) {
        switch (edge) {
            case 0: return pt.x >= clip.x;
            case 1: return pt.x <= clip.x + clip.w;
            case 2: return pt.y >= clip.y;
            default: return pt.y <= clip.y + clip.h;
        }
    };
    auto intersect = [&](const BezierPt& a, const BezierPt& b, int edge) {
        float tt = 0.0f;
        switch (edge) {
            case 0: tt = (clip.x - a.x) / (b.x - a.x); break;
            case 1: tt = (clip.x + clip.w - a.x) / (b.x - a.x); break;
            case 2: tt = (clip.y - a.y) / (b.y - a.y); break;
            default: tt = (clip.y + clip.h - a.y) / (b.y - a.y); break;
        }
        return BezierPt{a.x + (b.x - a.x) * tt, a.y + (b.y - a.y) * tt};
    };
    for (int edge = 0; edge < 4; ++edge) {
        std::vector<BezierPt> out;
        const size_t m = poly.size();
        for (size_t i = 0; i < m; ++i) {
            const BezierPt cur = poly[i];
            const BezierPt prev = poly[(i + m - 1) % m];
            const bool cur_in = inside(cur, edge);
            const bool prev_in = inside(prev, edge);
            if (cur_in != prev_in) out.push_back(intersect(prev, cur, edge));
            if (cur_in) out.push_back(cur);
        }
        poly.swap(out);
        if (poly.size() < 3) return;
    }
}

// Fills a closed outline (bezier-smoothed by `radius`, clipped to `clip`
// when set) with antialiased boundary triangles appended to `tris`
// (9 floats per vertex: position, straight RGBA, edge-mask triple).
void emit_filled_polygon(const std::vector<BezierPt>& verts, float radius,
                         float r, float g, float b, float a,
                         const Rect& clip, bool has_clip,
                         std::vector<float>& tris) {
    std::vector<BezierPt> poly = bezier_outline(verts, radius);
    if (std::getenv("BAMBOO_SEL_DEBUG")) {
        float mnx = 1e9f, mny = 1e9f, mxx = -1e9f, mxy = -1e9f;
        for (const auto& pt : poly) {
            mnx = std::min(mnx, pt.x); mny = std::min(mny, pt.y);
            mxx = std::max(mxx, pt.x); mxy = std::max(mxy, pt.y);
        }
        std::fprintf(stderr, "[selpoly] verts=%zu poly=%zu bbox=%.0f,%.0f %.0fx%.0f\n",
                     verts.size(), poly.size(), double(mnx), double(mny),
                     double(mxx - mnx), double(mxy - mny));
    }
    if (poly.size() < 3) return;
    if (has_clip) clip_outline(poly, clip);
    if (poly.size() < 3) return;
    std::vector<int> idx(poly.size());
    for (size_t i = 0; i < poly.size(); ++i) idx[i] = (int)i;
    auto cross = [&](const BezierPt& o, const BezierPt& aa, const BezierPt& bb) {
        return (aa.x - o.x) * (bb.y - o.y) - (aa.y - o.y) * (bb.x - o.x);
    };
    auto pointInTri = [&](const BezierPt& pt, const BezierPt& aa,
                          const BezierPt& bb, const BezierPt& cc) {
        float c1 = cross(aa, bb, pt);
        float c2 = cross(bb, cc, pt);
        float c3 = cross(cc, aa, pt);
        bool hasNeg = (c1 < 0) || (c2 < 0) || (c3 < 0);
        bool hasPos = (c1 > 0) || (c2 > 0) || (c3 > 0);
        return !(hasNeg && hasPos);
    };
    float sa = 0;
    for (size_t i = 0; i < poly.size(); ++i) {
        size_t j = (i + 1) % poly.size();
        sa += poly[i].x * poly[j].y - poly[j].x * poly[i].y;
    }
    if (sa < 0) std::reverse(poly.begin(), poly.end());
    idx.resize(poly.size());
    for (size_t i = 0; i < poly.size(); ++i) idx[i] = (int)i;

    std::vector<std::array<BezierPt, 3>> collected;
    int guard = 0;
    const int maxGuard = (int)(poly.size() * poly.size() + 32);
    while (idx.size() > 3 && guard++ < maxGuard) {
        bool clipped = false;
        int nidx = (int)idx.size();
        for (int i = 0; i < nidx; ++i) {
            int i0 = idx[(i + nidx - 1) % nidx];
            int i1 = idx[i];
            int i2 = idx[(i + 1) % nidx];
            const BezierPt& pa = poly[i0];
            const BezierPt& pb = poly[i1];
            const BezierPt& pc = poly[i2];
            if (cross(pa, pb, pc) <= 1e-6f) continue;
            bool anyInside = false;
            for (int k = 0; k < nidx; ++k) {
                int ik = idx[k];
                if (ik == i0 || ik == i1 || ik == i2) continue;
                if (pointInTri(poly[ik], pa, pb, pc)) { anyInside = true; break; }
            }
            if (anyInside) continue;
            collected.push_back({pa, pb, pc});
            idx.erase(idx.begin() + i);
            clipped = true;
            break;
        }
        if (!clipped) {
            for (size_t i = 1; i + 1 < idx.size(); ++i) {
                collected.push_back({poly[idx[0]], poly[idx[i]], poly[idx[i + 1]]});
            }
            idx.clear();
            break;
        }
    }
    if (idx.size() == 3) {
        collected.push_back({poly[idx[0]], poly[idx[1]], poly[idx[2]]});
    }

    // Compute boundary edges: an edge is boundary if it appears in
    // exactly one collected triangle.
    auto edgeKey = [](const BezierPt& pa, const BezierPt& pb) {
        long long ax = (long long)(pa.x * 1000.0f), ay = (long long)(pa.y * 1000.0f);
        long long bx = (long long)(pb.x * 1000.0f), by = (long long)(pb.y * 1000.0f);
        if (ax > bx || (ax == bx && ay > by)) { std::swap(ax, bx); std::swap(ay, by); }
        return std::make_pair(std::make_pair(ax, ay), std::make_pair(bx, by));
    };
    std::map<std::pair<std::pair<long long, long long>, std::pair<long long, long long>>, int> edgeCount;
    for (const auto& tri : collected) {
        edgeCount[edgeKey(tri[0], tri[1])]++;
        edgeCount[edgeKey(tri[1], tri[2])]++;
        edgeCount[edgeKey(tri[2], tri[0])]++;
    }
    auto isBoundary = [&](const BezierPt& pa, const BezierPt& pb) {
        return edgeCount[edgeKey(pa, pb)] == 1;
    };

    // The tri pipeline blends (One, OneMinusSrcAlpha): RGB premultiplied.
    const float pr = r * a, pg = g * a, pb = b * a;
    for (const auto& tri : collected) {
        float m0 = isBoundary(tri[1], tri[2]) ? 1.0f : 0.0f;
        float m1 = isBoundary(tri[2], tri[0]) ? 1.0f : 0.0f;
        float m2 = isBoundary(tri[0], tri[1]) ? 1.0f : 0.0f;
        tris.push_back(tri[0].x); tris.push_back(tri[0].y); tris.push_back(pr); tris.push_back(pg); tris.push_back(pb); tris.push_back(a); tris.push_back(m0); tris.push_back(m1); tris.push_back(m2);
        tris.push_back(tri[1].x); tris.push_back(tri[1].y); tris.push_back(pr); tris.push_back(pg); tris.push_back(pb); tris.push_back(a); tris.push_back(m0); tris.push_back(m1); tris.push_back(m2);
        tris.push_back(tri[2].x); tris.push_back(tri[2].y); tris.push_back(pr); tris.push_back(pg); tris.push_back(pb); tris.push_back(a); tris.push_back(m0); tris.push_back(m1); tris.push_back(m2);
    }
}

wgpu::RenderPipeline make_pipeline(wgpu::Device device, wgpu::ShaderModule vertex,
                                   wgpu::ShaderModule fragment,
                                   wgpu::PipelineLayout layout, wgpu::TextureFormat format,
                                   bool blended, const char* label) {
    wgpu::BlendState blend{};
    blend.color.operation = wgpu::BlendOperation::Add;
    blend.color.srcFactor = wgpu::BlendFactor::One;
    blend.color.dstFactor = wgpu::BlendFactor::OneMinusSrcAlpha;
    blend.alpha.operation = wgpu::BlendOperation::Add;
    blend.alpha.srcFactor = wgpu::BlendFactor::One;
    blend.alpha.dstFactor = wgpu::BlendFactor::OneMinusSrcAlpha;

    wgpu::ColorTargetState target{};
    target.format = format;
    // Opaque primitives write their colour directly: One/OneMinusSrcAlpha with
    // alpha 1 is the identity, so the blend unit can be skipped entirely.
    target.blend = blended ? &blend : nullptr;
    target.writeMask = wgpu::ColorWriteMask::All;

    wgpu::FragmentState fragment_state{};
    fragment_state.module = fragment;
    fragment_state.entryPoint = "fs_main";
    fragment_state.targetCount = 1;
    fragment_state.targets = &target;

    wgpu::RenderPipelineDescriptor desc{};
    desc.label = label;
    desc.layout = layout;
    desc.vertex.module = vertex;
    desc.vertex.entryPoint = "vs_main";
    desc.primitive.topology = wgpu::PrimitiveTopology::TriangleList;
    desc.multisample.count = 1;
    desc.fragment = &fragment_state;
    ++bench::counters().gpu_pipelines;
    return device.CreateRenderPipeline(&desc);
}

} // namespace

wgpu::BufferUsage buffer_usage(wgpu::BufferUsage a, wgpu::BufferUsage b) {
    return wgpu::BufferUsage(uint64_t(a) | uint64_t(b));
}

// SPIR-V blobs are generated at build time and available through
// BAMBOO_SPIRV=1. Measured with this Dawn build, the WGSL path is faster
// (SPIR-V is re-parsed and validated internally), so WGSL remains the default.
wgpu::ShaderModule make_wgsl(wgpu::Device device, const char* code, const char* label) {
    wgpu::ShaderSourceWGSL wgsl{};
    wgsl.code = code;
    wgpu::ShaderModuleDescriptor desc{};
    desc.nextInChain = &wgsl;
    desc.label = label;
    return device.CreateShaderModule(&desc);
}

bool Renderer::init(wgpu::Device device, wgpu::Queue queue, wgpu::TextureFormat format,
                    wgpu::Instance instance) {
    m_instance = instance;
    m_device = device;
    m_queue = queue;
    m_format = format;

    const bool use_spirv = std::getenv("BAMBOO_SPIRV") != nullptr;
    wgpu::ShaderModule rect_vs, rect_fs, text_vs, text_fs;
    wgpu::ShaderModule image_vs, image_fs, tri_vs, tri_fs;
    if (use_spirv) {
        // Tint emits one entry point per binary, so SPIR-V needs two modules.
        rect_vs = make_spirv(device, kRectVsSPIRV, sizeof(kRectVsSPIRV), "bamboo rect vs");
        rect_fs = make_spirv(device, kRectFsSPIRV, sizeof(kRectFsSPIRV), "bamboo rect fs");
        text_vs = make_spirv(device, kTextVsSPIRV, sizeof(kTextVsSPIRV), "bamboo text vs");
        text_fs = make_spirv(device, kTextFsSPIRV, sizeof(kTextFsSPIRV), "bamboo text fs");
        image_vs = make_spirv(device, kImageVsSPIRV, sizeof(kImageVsSPIRV), "bamboo image vs");
        image_fs = make_spirv(device, kImageFsSPIRV, sizeof(kImageFsSPIRV), "bamboo image fs");
        tri_vs = make_spirv(device, kTriVsSPIRV, sizeof(kTriVsSPIRV), "bamboo tri vs");
        tri_fs = make_spirv(device, kTriFsSPIRV, sizeof(kTriFsSPIRV), "bamboo tri fs");
        bench::counters().gpu_shader_modules += 8;
    } else {
        // WGSL modules carry both entry points: one compile per shader instead
        // of two. This is the default path and a measurable startup saving.
        rect_vs = rect_fs = make_wgsl(device, kRectWGSL, "bamboo rect");
        text_vs = text_fs = make_wgsl(device, kTextWGSL, "bamboo text");
        image_vs = image_fs = make_wgsl(device, kImageWGSL, "bamboo image");
        tri_vs = tri_fs = make_wgsl(device, kTriWGSL, "bamboo tri");
        bench::counters().gpu_shader_modules += 4;
    }
    m_rect_shader = rect_vs;
    m_text_shader = text_vs;
    m_image_shader = image_vs;
    m_tri_shader = tri_vs;

    // ── rect bind group layout ──────────────────────────────────────────────
    wgpu::BindGroupLayoutEntry rect_entries[2]{};
    rect_entries[0].binding = 0;
    rect_entries[0].visibility = stages(wgpu::ShaderStage::Vertex, wgpu::ShaderStage::Fragment);
    rect_entries[0].buffer.type = wgpu::BufferBindingType::Uniform;
    rect_entries[0].buffer.minBindingSize = 16;
    rect_entries[1].binding = 1;
    // Instance data is read by the vertex shader only: the fragment shader
    // receives the fields as flat varyings.
    rect_entries[1].visibility = wgpu::ShaderStage::Vertex;
    rect_entries[1].buffer.type = wgpu::BufferBindingType::ReadOnlyStorage;

    wgpu::BindGroupLayoutDescriptor rect_layout_desc{};
    rect_layout_desc.entryCount = 2;
    rect_layout_desc.entries = rect_entries;
    m_rect_layout = device.CreateBindGroupLayout(&rect_layout_desc);

    // ── text bind group layout ──────────────────────────────────────────────
    wgpu::BindGroupLayoutEntry text_entries[4]{};
    text_entries[0].binding = 0;
    text_entries[0].visibility = stages(wgpu::ShaderStage::Vertex, wgpu::ShaderStage::Fragment);
    text_entries[0].buffer.type = wgpu::BufferBindingType::Uniform;
    text_entries[0].buffer.minBindingSize = 16;
    text_entries[1].binding = 1;
    text_entries[1].visibility = wgpu::ShaderStage::Vertex;
    text_entries[1].buffer.type = wgpu::BufferBindingType::ReadOnlyStorage;
    text_entries[2].binding = 2;
    text_entries[2].visibility = wgpu::ShaderStage::Fragment;
    text_entries[2].texture.sampleType = wgpu::TextureSampleType::Float;
    text_entries[2].texture.viewDimension = wgpu::TextureViewDimension::e2D;
    text_entries[3].binding = 3;
    text_entries[3].visibility = wgpu::ShaderStage::Fragment;
    text_entries[3].sampler.type = wgpu::SamplerBindingType::Filtering;

    wgpu::BindGroupLayoutDescriptor text_layout_desc{};
    text_layout_desc.entryCount = 4;
    text_layout_desc.entries = text_entries;
    m_text_layout = device.CreateBindGroupLayout(&text_layout_desc);

    // ── image (RGBA icon) bind group layout ─────────────────────────────────
    wgpu::BindGroupLayoutEntry image_entries[4]{};
    image_entries[0].binding = 0;
    image_entries[0].visibility = stages(wgpu::ShaderStage::Vertex, wgpu::ShaderStage::Fragment);
    image_entries[0].buffer.type = wgpu::BufferBindingType::Uniform;
    image_entries[0].buffer.minBindingSize = 16;
    image_entries[1].binding = 1;
    image_entries[1].visibility = wgpu::ShaderStage::Vertex;
    image_entries[1].buffer.type = wgpu::BufferBindingType::ReadOnlyStorage;
    image_entries[2].binding = 2;
    image_entries[2].visibility = wgpu::ShaderStage::Fragment;
    image_entries[2].texture.sampleType = wgpu::TextureSampleType::Float;
    image_entries[2].texture.viewDimension = wgpu::TextureViewDimension::e2D;
    image_entries[3].binding = 3;
    image_entries[3].visibility = wgpu::ShaderStage::Fragment;
    image_entries[3].sampler.type = wgpu::SamplerBindingType::Filtering;

    wgpu::BindGroupLayoutDescriptor image_layout_desc{};
    image_layout_desc.entryCount = 4;
    image_layout_desc.entries = image_entries;
    m_image_layout = device.CreateBindGroupLayout(&image_layout_desc);

    // ── pipeline layouts ────────────────────────────────────────────────────
    wgpu::PipelineLayoutDescriptor rect_pl{};
    rect_pl.bindGroupLayoutCount = 1;
    rect_pl.bindGroupLayouts = &m_rect_layout;
    m_rect_pipeline_layout = device.CreatePipelineLayout(&rect_pl);

    wgpu::PipelineLayoutDescriptor text_pl{};
    text_pl.bindGroupLayoutCount = 1;
    text_pl.bindGroupLayouts = &m_text_layout;
    m_text_pipeline_layout = device.CreatePipelineLayout(&text_pl);

    wgpu::PipelineLayoutDescriptor image_pl{};
    image_pl.bindGroupLayoutCount = 1;
    image_pl.bindGroupLayouts = &m_image_layout;
    m_image_pipeline_layout = device.CreatePipelineLayout(&image_pl);

    // tri bind group layout (uniform only)
    wgpu::BindGroupLayoutEntry tri_entry{};
    tri_entry.binding = 0;
    tri_entry.visibility = stages(wgpu::ShaderStage::Vertex, wgpu::ShaderStage::Fragment);
    tri_entry.buffer.type = wgpu::BufferBindingType::Uniform;
    tri_entry.buffer.minBindingSize = 16;
    wgpu::BindGroupLayoutDescriptor tri_bgl_desc{};
    tri_bgl_desc.entryCount = 1;
    tri_bgl_desc.entries = &tri_entry;
    m_tri_layout = device.CreateBindGroupLayout(&tri_bgl_desc);

    wgpu::PipelineLayoutDescriptor tri_pl{};
    tri_pl.bindGroupLayoutCount = 1;
    tri_pl.bindGroupLayouts = &m_tri_layout;
    m_tri_pipeline_layout = device.CreatePipelineLayout(&tri_pl);

    // tri pipeline (vertex buffer: pos float2 + color float4)
    {
        wgpu::VertexAttribute attrs[3]{};
        attrs[0].format = wgpu::VertexFormat::Float32x2;
        attrs[0].offset = 0;
        attrs[0].shaderLocation = 0;
        attrs[1].format = wgpu::VertexFormat::Float32x4;
        attrs[1].offset = 8;
        attrs[1].shaderLocation = 1;
        attrs[2].format = wgpu::VertexFormat::Float32x3;
        attrs[2].offset = 24;
        attrs[2].shaderLocation = 2;
        wgpu::VertexBufferLayout vbl{};
        vbl.arrayStride = 36;
        vbl.stepMode = wgpu::VertexStepMode::Vertex;
        vbl.attributeCount = 3;
        vbl.attributes = attrs;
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
        wgpu::FragmentState fs{};
        fs.module = tri_fs;
        fs.entryPoint = "fs_main";
        fs.targetCount = 1;
        fs.targets = &target;
        wgpu::RenderPipelineDescriptor desc{};
        desc.label = "bamboo tri pipeline";
        desc.layout = m_tri_pipeline_layout;
        desc.vertex.module = tri_vs;
        desc.vertex.entryPoint = "vs_main";
        desc.vertex.bufferCount = 1;
        desc.vertex.buffers = &vbl;
        desc.primitive.topology = wgpu::PrimitiveTopology::TriangleList;
        desc.multisample.count = 1;
        desc.fragment = &fs;
        m_tri_pipeline = device.CreateRenderPipeline(&desc);
    }

    init_blur_pipelines(device, format);

    m_rect_pipeline = make_pipeline(device, rect_vs, rect_fs, m_rect_pipeline_layout, format,
                                    true, "bamboo rect pipeline");
    m_rect_opaque_pipeline =
        make_pipeline(device, rect_vs, rect_fs, m_rect_pipeline_layout, format, false,
                      "bamboo rect opaque pipeline");
    m_text_pipeline = make_pipeline(device, text_vs, text_fs, m_text_pipeline_layout, format,
                                    true, "bamboo text pipeline");
    m_image_pipeline = make_pipeline(device, image_vs, image_fs, m_image_pipeline_layout,
                                     format, true, "bamboo image pipeline");

    // ── global uniform ──────────────────────────────────────────────────────
    wgpu::BufferDescriptor uniform_desc{};
    uniform_desc.label = "bamboo globals";
    uniform_desc.size = 16;
    uniform_desc.usage = buffer_usage(wgpu::BufferUsage::Uniform, wgpu::BufferUsage::CopyDst);
    m_uniform = device.CreateBuffer(&uniform_desc);

    // Placeholder buffers so bind groups are always valid.
    wgpu::BufferDescriptor dummy{};
    dummy.size = kRectStride;
    dummy.usage = buffer_usage(wgpu::BufferUsage::Storage, wgpu::BufferUsage::CopyDst);
    m_rect_buffer = device.CreateBuffer(&dummy);
    m_rect_capacity = dummy.size;

    dummy.size = kGlyphStride;
    m_glyph_buffer = device.CreateBuffer(&dummy);
    m_glyph_capacity = dummy.size;

    dummy.size = kImageStride;
    m_image_buffer = device.CreateBuffer(&dummy);
    m_image_capacity = dummy.size;

    dummy.size = 24 * 1024;
    dummy.usage = buffer_usage(wgpu::BufferUsage::Vertex, wgpu::BufferUsage::CopyDst);
    m_tri_buffer = device.CreateBuffer(&dummy);
    m_tri_capacity = dummy.size;
    bench::counters().gpu_buffers += 5;

    if (!m_atlas.init(device, queue, 2048)) {
        BAMBOO_ERROR("Renderer: glyph atlas init failed");
        return false;
    }
    // The icon atlas is created lazily by ensure_icon_atlas() on first use.
    if (!m_image_cache.init(device, queue)) {
        BAMBOO_ERROR("Renderer: image cache init failed");
        return false;
    }

    m_rects.reserve(2048);
    m_glyphs.reserve(4096);
    m_images.reserve(256);
    m_rasters.reserve(64);
    m_raster_images.reserve(64);

    return bool(m_rect_pipeline) && bool(m_rect_opaque_pipeline) && bool(m_text_pipeline) &&
           bool(m_image_pipeline) && bool(m_tri_pipeline) && bool(m_blur_pipeline) &&
           bool(m_composite_pipeline) && bool(m_blit_pipeline);
}

bool Renderer::ensure_icon_atlas() {
    if (m_icon_atlas_ready) return true;
    // 1024 instead of 2048: 4 MB of RGBA instead of 16 MB. If a heavy icon set
    // fills it, IconAtlas flushes and re-packs instead of growing.
    m_icon_atlas_ready = m_icon_atlas.init(m_device, m_queue, 1024);
    if (!m_icon_atlas_ready) {
        BAMBOO_ERROR("Renderer: icon atlas init failed");
    }
    return m_icon_atlas_ready;
}

void Renderer::ensure_buffers(size_t rect_count, size_t glyph_count, size_t image_count, size_t tri_vertex_count) {
    const uint64_t rect_bytes = std::max<uint64_t>(kRectStride, rect_count * kRectStride);
    if (rect_bytes > m_rect_capacity) {
        uint64_t size = m_rect_capacity;
        while (size < rect_bytes) size *= 2;

        wgpu::BufferDescriptor desc{};
        desc.label = "bamboo rect instances";
        desc.size = size;
        desc.usage = buffer_usage(wgpu::BufferUsage::Storage, wgpu::BufferUsage::CopyDst);
        m_rect_buffer = m_device.CreateBuffer(&desc);
        m_rect_capacity = size;
    }

    const uint64_t glyph_bytes = std::max<uint64_t>(kGlyphStride, glyph_count * kGlyphStride);
    if (glyph_bytes > m_glyph_capacity) {
        uint64_t size = m_glyph_capacity;
        while (size < glyph_bytes) size *= 2;

        wgpu::BufferDescriptor desc{};
        desc.label = "bamboo glyph instances";
        desc.size = size;
        desc.usage = buffer_usage(wgpu::BufferUsage::Storage, wgpu::BufferUsage::CopyDst);
        m_glyph_buffer = m_device.CreateBuffer(&desc);
        m_glyph_capacity = size;
    }

    const uint64_t image_bytes = std::max<uint64_t>(kImageStride, image_count * kImageStride);
    if (image_bytes > m_image_capacity) {
        uint64_t size = m_image_capacity;
        while (size < image_bytes) size *= 2;

        wgpu::BufferDescriptor desc{};
        desc.label = "bamboo image instances";
        desc.size = size;
        desc.usage = buffer_usage(wgpu::BufferUsage::Storage, wgpu::BufferUsage::CopyDst);
        m_image_buffer = m_device.CreateBuffer(&desc);
        m_image_capacity = size;
    }

    const uint64_t tri_bytes = std::max<uint64_t>(24, tri_vertex_count * 24);
    if (tri_bytes > m_tri_capacity) {
        uint64_t size = m_tri_capacity ? m_tri_capacity : 24 * 1024;
        while (size < tri_bytes) size *= 2;

        wgpu::BufferDescriptor desc{};
        desc.label = "bamboo tri vertices";
        desc.size = size;
        desc.usage = buffer_usage(wgpu::BufferUsage::Vertex, wgpu::BufferUsage::CopyDst);
        m_tri_buffer = m_device.CreateBuffer(&desc);
        m_tri_capacity = size;
    }
}

bool Renderer::ensure_scene(uint32_t width, uint32_t height) {
    if (width == 0 || height == 0) return false;
    if (m_scene && m_scene_w == width && m_scene_h == height) return true;

    wgpu::TextureDescriptor desc{};
    desc.label = "bamboo scene";
    desc.usage = wgpu::TextureUsage::RenderAttachment | wgpu::TextureUsage::TextureBinding |
                 wgpu::TextureUsage::CopySrc | wgpu::TextureUsage::CopyDst;
    desc.dimension = wgpu::TextureDimension::e2D;
    desc.size = {width, height, 1};
    desc.format = m_format;
    desc.mipLevelCount = 1;
    desc.sampleCount = 1;
    m_scene = m_device.CreateTexture(&desc);
    if (!m_scene) return false;
    m_scene_view = m_scene.CreateView();
    m_scene_w = width;
    m_scene_h = height;
    // Scratch textures are tied to the old target size.
    m_blur_targets.clear();
    return true;
}

Renderer::BlurTarget& Renderer::acquire_blur_target(uint32_t w, uint32_t h, uint32_t down) {
    for (BlurTarget& target : m_blur_targets) {
        if (!target.in_use && target.w == w && target.h == h && target.down == down) {
            target.in_use = true;
            return target;
        }
    }

    BlurTarget target;
    target.w = w;
    target.h = h;
    target.down = down;
    target.in_use = true;
    wgpu::TextureDescriptor desc{};
    desc.label = "bamboo blur scratch";
    desc.usage = wgpu::TextureUsage::RenderAttachment | wgpu::TextureUsage::TextureBinding |
                 wgpu::TextureUsage::CopyDst | wgpu::TextureUsage::CopySrc;
    desc.dimension = wgpu::TextureDimension::e2D;
    desc.size = {w, h, 1};
    desc.format = m_format;
    desc.mipLevelCount = 1;
    desc.sampleCount = 1;
    target.a = m_device.CreateTexture(&desc);
    desc.size = {(w + down - 1) / down, (h + down - 1) / down, 1};
    target.b = m_device.CreateTexture(&desc);
    target.c = m_device.CreateTexture(&desc);
    target.a_view = target.a.CreateView();
    target.b_view = target.b.CreateView();
    target.c_view = target.c.CreateView();

    // Compute box-blur ping-pong pair, RGBA8 so it can be a storage texture.
    wgpu::TextureDescriptor storage_desc{};
    storage_desc.label = "bamboo box blur scratch";
    storage_desc.usage = wgpu::TextureUsage::StorageBinding | wgpu::TextureUsage::TextureBinding;
    storage_desc.dimension = wgpu::TextureDimension::e2D;
    storage_desc.size = desc.size;
    storage_desc.format = wgpu::TextureFormat::RGBA8Unorm;
    storage_desc.mipLevelCount = 1;
    storage_desc.sampleCount = 1;
    target.d = m_device.CreateTexture(&storage_desc);
    target.e = m_device.CreateTexture(&storage_desc);
    target.d_view = target.d.CreateView();
    target.e_view = target.e.CreateView();
    target.d_storage = target.d.CreateView();
    target.e_storage = target.e.CreateView();
    m_blur_targets.push_back(std::move(target));
    return m_blur_targets.back();
}

uint32_t Renderer::effect_param_slot() {
    // Uniform offsets must respect minUniformBufferOffsetAlignment (256).
    constexpr uint32_t kSlot = 256;
    const uint32_t offset = m_effect_param_slots * kSlot;
    ++m_effect_param_slots;
    return offset;
}

int Renderer::layer_slot(int index) {
    for (size_t i = 0; i < m_layers.size(); ++i) {
        if (m_layers[i].index == index) return int(i);
    }
    m_layers.emplace_back();
    m_layers.back().index = index;
    return int(m_layers.size() - 1);
}

// Two styles, mixed: what a hover transition actually paints. Colors, radii,
// border and opacity are the fields a hover style changes; the geometry
// transform below moves the result without touching layout.
Style blend_style(const Style& from, const Style& to, float t) {
    Style out = from;
    out.bg = mix(from.bg, to.bg, t);
    out.border_color = mix(from.border_color, to.border_color, t);
    out.text_color = mix(from.text_color, to.text_color, t);
    out.opacity = from.opacity + (to.opacity - from.opacity) * t;
    out.border_width = from.border_width + (to.border_width - from.border_width) * t;
    out.radius.tl = from.radius.tl + (to.radius.tl - from.radius.tl) * t;
    out.radius.tr = from.radius.tr + (to.radius.tr - from.radius.tr) * t;
    out.radius.br = from.radius.br + (to.radius.br - from.radius.br) * t;
    out.radius.bl = from.radius.bl + (to.radius.bl - from.radius.bl) * t;
    out.anim_offset_x = from.anim_offset_x + (to.anim_offset_x - from.anim_offset_x) * t;
    out.anim_offset_y = from.anim_offset_y + (to.anim_offset_y - from.anim_offset_y) * t;
    out.anim_scale = from.anim_scale + (to.anim_scale - from.anim_scale) * t;
    // Backdrop effects transition too (a glass that swells under the pointer).
    out.effect = mix(from.effect, to.effect, t);
    return out;
}

void Renderer::paint(const Frame& frame, NodeId id, float opacity, float scale,
                     double now_seconds, const Theme& theme, int layer, int inherited,
                     const Rect& clip, bool has_clip, float anim_dx, float anim_dy) {
    if (has_clip && (clip.w <= 0.0f || clip.h <= 0.0f)) return;

    const Node& node = frame.node(id);
    const Style& style = node.style;
    // Hover animates between the two styles instead of swapping them; a
    // component that only declares hover_style gets the transition for free.
    const float hover_mix =
        node.has_hover_style ? std::clamp(node.hover_mix, 0.0f, 1.0f) : 0.0f;
    Style blended;
    const Style& paint_style =
        hover_mix >= 1.0f ? node.hover_style
                          : (hover_mix <= 0.0f ? style
                                               : (blended = blend_style(style, node.hover_style,
                                                                        hover_mix),
                                                  blended));

    // Paint-only animation transform: this node's own box scales about its
    // centre and the accumulated offset shifts it, and with it the subtree.
    Rect box = node.rect;
    if (style.anim_scale > 0.0f && style.anim_scale != 1.0f) {
        const float cx = box.x + box.w * 0.5f;
        const float cy = box.y + box.h * 0.5f;
        box.w *= style.anim_scale;
        box.h *= style.anim_scale;
        box.x = cx - box.w * 0.5f;
        box.y = cy - box.h * 0.5f;
    }
    box.x += anim_dx + style.anim_offset_x;
    box.y += anim_dy + style.anim_offset_y;
    // Cull entire subtrees that fall outside the current clip: a long list
    // scrolls without painting (or walking) its off-screen rows.
    if (has_clip) {
        const Rect& r = node.rect;
        if (r.x + r.w <= clip.x || r.x >= clip.x + clip.w ||
            r.y + r.h <= clip.y || r.y >= clip.y + clip.h) {
            return;
        }
    }

    const float op = opacity * paint_style.opacity;
    if (op <= 0.001f) return;

    // A non-zero index opens a layer for this subtree. Descendants stay in it:
    // a child z-index lower than the layer that already encloses it cannot
    // escape below that layer's own background (CSS stacking contexts are
    // nested, not global). Only a higher index opens a new layer on top.
    int effective = inherited;
    if (style.index != 0) {
        if (layer >= 0 && style.index < inherited) {
            effective = inherited;
        } else {
            effective = style.index;
        }
    }
    const int slot = effective != inherited ? layer_slot(effective) : layer;
    auto& rects = slot < 0 ? m_rects : m_layers[slot].rects;
    auto& glyphs = slot < 0 ? m_glyphs : m_layers[slot].glyphs;
    auto& images = slot < 0 ? m_images : m_layers[slot].images;
    auto& tris = slot < 0 ? m_tris : m_layers[slot].tris;
    auto& rasters = slot < 0 ? m_rasters : m_layers[slot].rasters;
    auto& raster_images = slot < 0 ? m_raster_images : m_layers[slot].raster_images;
    auto& blurs = slot < 0 ? m_base_blurs : m_layers[slot].blurs;

    // Anything whose box misses both the window and the inherited clip is not
    // painted at all. The vertex shader would cull it too; skipping it here
    // also keeps the instance buffers small while a long list scrolls.
    const Rect& limit = has_clip ? clip : frame.viewport();
    auto on_screen = [&](const Rect& r) {
        return r.w > 0.0f && r.h > 0.0f && r.x + r.w > limit.x &&
               r.x < limit.x + limit.w && r.y + r.h > limit.y &&
               r.y < limit.y + limit.h;
    };

    auto damage_intersects = [&](const Rect& r) {
        if (!m_partial) return true;
        for (const Rect& d : m_damage) {
            if (r.x < d.x + d.w && r.x + r.w > d.x && r.y < d.y + d.h &&
                r.y + r.h > d.y) {
                return true;
            }
        }
        return false;
    };

    auto fill = [&](Rect rect, Radius4 radius, Color color, Color border_color,
                    float border_width) {
        if (rect.w <= 0.0f || rect.h <= 0.0f) return;
        if (!color.visible() && !border_color.visible()) return;
        if (m_partial && !damage_intersects(rect)) return;
        RectInstance instance{};
        instance.rect[0] = rect.x;
        instance.rect[1] = rect.y;
        instance.rect[2] = rect.w;
        instance.rect[3] = rect.h;
        instance.radius[0] = radius.tl;
        instance.radius[1] = radius.tr;
        instance.radius[2] = radius.br;
        instance.radius[3] = radius.bl;
        instance.params[0] = border_width;
        write_color(instance.color, color, op);
        write_color(instance.border_color, border_color, op);
        write_clip(instance.clip, clip, has_clip);
        rects.push_back(instance);
    };

    // Partial frames: clear damaged rects in the retained texture before
    // any content (root call only; fill() gates itself by damage too).
    if (m_partial && !m_damage_cleared) {
        m_damage_cleared = true;
        if (!m_damage_full) {
            for (const Rect& d : m_damage) {
                fill(d, Radius4{}, theme.bg, colors::transparent, 0.0f);
            }
        }
    }

    // Subtree memo for partial frames: an unchanged subtree (same sub_hash
    // at this path) whose box misses every damage rect keeps its retained
    // pixels, so the whole walk is skipped. If it intersects damage it must
    // repaint, because the damage-clear above already erased that area.
    if (m_partial && m_skip_ids.count(id) && !damage_intersects(box)) return;

    // Leaf cull for partial frames: untouched leaves emit nothing. Use the
    // painted box (it carries the drag/anim offsets): `node.rect` is the
    // layout origin, so a node travelling on the drag layer would lose its
    // glyphs/icons as soon as the pointer leaves the original slot.
    if (m_partial && node.children.empty() && !damage_intersects(box)) return;

    // Paint order across batches: a segment draws rects, triangles, glyphs and
    // icons, then raster images. A node painted after an image it overlaps
    // would land under it, so it opens a new segment first: a barrier with no
    // effect (kind None). Images that only sit side by side never pay for it.
    {
        Rect& area = slot < 0 ? m_base_raster_area : m_layers[slot].raster_area;
        bool& pending = slot < 0 ? m_base_raster_pending : m_layers[slot].raster_pending;
        if (pending && on_screen(box) && box.x < area.x + area.w && area.x < box.x + box.w &&
            box.y < area.y + area.h && area.y < box.y + box.h) {
            BlurOp split{};
            split.kind = EffectKind::None;
            split.rects = rects.size();
            split.glyphs = glyphs.size();
            split.images = images.size();
            split.rasters = rasters.size();
            split.tris = tris.size();
            blurs.push_back(split);
            pending = false;
            area = Rect{};
        }
    }

    // The surface this node lies on is its nearest painted ancestor; its own
    // background becomes the surface of its subtree (restored on return).
    struct SurfaceScope {
        Color& ref;
        Color saved;
        ~SurfaceScope() { ref = saved; }
    };
    const SurfaceScope surface_scope{m_paint_surface, m_paint_surface};

    // Backdrop effect: everything painted before this node is blurred and
    // blended back before the node's own content is drawn, which is exactly
    // CSS backdrop-filter semantics. The barrier records the current instance
    // counts so the encoder can split the batches at this point.
    // Grain and border beam are post-content effects: they run after the node
    // is painted (see the barrier before the scrollbars), so they must not
    // open a backdrop barrier here.
    const bool grain_post =
        paint_style.effect.enabled() && paint_style.effect.kind == EffectKind::Grain;
    const bool beam_post =
        paint_style.effect.enabled() && paint_style.effect.kind == EffectKind::BorderBeam;
    if (paint_style.effect.enabled() && !grain_post && !beam_post && on_screen(box)) {
        const Rect visible = has_clip ? intersect_rect(box, clip) : box;
        if (visible.w > 0.0f && visible.h > 0.0f) {
            BlurOp op{};
            op.rect[0] = visible.x;
            op.rect[1] = visible.y;
            op.rect[2] = visible.w;
            op.rect[3] = visible.h;
            op.node[0] = box.x;
            op.node[1] = box.y;
            op.node[2] = box.w;
            op.node[3] = box.h;
            op.sigma = paint_style.effect.blur;
            op.kind = paint_style.effect.kind;
            op.radius[0] = paint_style.radius.tl;
            op.radius[1] = paint_style.radius.tr;
            op.radius[2] = paint_style.radius.br;
            op.radius[3] = paint_style.radius.bl;
            op.mask_top = paint_style.effect.mask_top;
            op.mask_bottom = paint_style.effect.mask_bottom;
            op.glass = paint_style.effect.glass;
            op.vibrancy = paint_style.effect.vibrancy;
            op.surface = m_paint_surface;
            if (op.kind == EffectKind::LiquidGlass && op.glass.cursor_light) {
                m_pointer_effects = true;
            }
            if (has_clip) {
                op.clip[0] = clip.x;
                op.clip[1] = clip.y;
                op.clip[2] = clip.w;
                op.clip[3] = clip.h;
            }
            op.rects = rects.size();
            op.glyphs = glyphs.size();
            op.images = images.size();
            op.rasters = rasters.size();
            op.tris = tris.size();
            bench::counters().blur_ops += 1;
            blurs.push_back(op);
        }
    }

    {
        auto over = [](Color under, Color c) {
            return mix(under, Color{c.r, c.g, c.b, 255}, float(c.a) / 255.0f);
        };
        if (paint_style.gradient.enabled) {
            m_paint_surface = over(m_paint_surface,
                                   mix(paint_style.gradient.from, paint_style.gradient.to, 0.5f));
        } else if (paint_style.bg.visible()) {
            m_paint_surface = over(m_paint_surface, paint_style.bg);
        }
    }

    if (on_screen(box)) {
        // Text nodes may have a surface too (inputs rely on this). A gradient
        // counts as a background even when the flat colour is transparent.
        const bool has_bg = paint_style.bg.visible() || paint_style.gradient.enabled;
        const bool has_border =
            paint_style.border_width > 0.0f && paint_style.border_color.visible();

        // One instance per layer, far to near, before the node's own paint. The
        // silhouette is this node's rect and radii, so the shadow always
        // matches the shape the component draws.
        for (int i = 0; i < paint_style.shadows.count &&
                    (!m_partial || damage_intersects(box)) && box.w > 0.0f &&
                            box.h > 0.0f;
             ++i) {
            const ShadowLayer& layer = paint_style.shadows.layers[i];
            const Color shadow = layer.color.visible() ? layer.color : theme.shadow_color;
            if (!shadow.visible()) continue;

            RectInstance instance{};
            const float shx = snap_pixel(box.x, scale);
            const float shy = snap_pixel(box.y, scale);
            const float shw = snap_pixel(box.x + box.w, scale) - shx;
            const float shh = snap_pixel(box.y + box.h, scale) - shy;
            instance.rect[0] = shx;
            instance.rect[1] = shy;
            instance.rect[2] = std::max(0.0f, shw);
            instance.rect[3] = std::max(0.0f, shh);
            float gx = 0.0f;
            float gy = 0.0f;
            shadow_growth(layer, gx, gy);
            const Radius4 radius = shadow_radius(paint_style.radius, gx < gy ? gx : gy);
            instance.radius[0] = radius.tl;
            instance.radius[1] = radius.tr;
            instance.radius[2] = radius.br;
            instance.radius[3] = radius.bl;
            instance.shadow[0] = std::clamp(layer.blur, 0.0f, kMaxShadowBlur);
            instance.shadow[1] = layer.spread;
            instance.shadow[2] = layer.spread_x;
            instance.shadow[3] = layer.spread_y;
            instance.shadow2[0] = layer.dx;
            instance.shadow2[1] = layer.dy;
            instance.shadow2[2] = std::max(0.0f, layer.intensity);
            instance.shadow2[3] = std::clamp(layer.opacity, 0.0f, 1.0f);
            instance.shape[0] = 4.0f; // shadow-only kind
            write_color(instance.shadow_color, shadow, op);
            write_clip(instance.clip, clip, has_clip);
            rects.push_back(instance);
        }

        if ((has_bg || has_border) && (!m_partial || damage_intersects(box))) {
            RectInstance instance{};
            const float sx = snap_pixel(box.x, scale);
            const float sy = snap_pixel(box.y, scale);
            const float ex = snap_pixel(box.x + box.w, scale);
            const float ey = snap_pixel(box.y + box.h, scale);
            instance.rect[0] = sx;
            instance.rect[1] = sy;
            instance.rect[2] = std::max(0.0f, ex - sx);
            instance.rect[3] = std::max(0.0f, ey - sy);
            instance.radius[0] = paint_style.radius.tl;
            instance.radius[1] = paint_style.radius.tr;
            instance.radius[2] = paint_style.radius.br;
            instance.radius[3] = paint_style.radius.bl;
            instance.params[0] = paint_style.border_width;
            // A plain rounded rect too can be a superellipse (Discord's
            // squircle): shape.y is free for kind 0.
            instance.shape[1] = paint_style.superellipse;
            write_color(instance.color, paint_style.bg, op);
            write_color(instance.border_color, paint_style.border_color, op);
            const Gradient& grad = paint_style.gradient;
            if (grad.enabled) {
                write_color(instance.grad_from, grad.from, op);
                write_color(instance.grad_to, grad.to, op);
                instance.params[1] = grad.angle * 3.14159265358979323846f / 180.0f;
                instance.params[2] = 1.0f;
            }
            write_clip(instance.clip, clip, has_clip);
            rects.push_back(instance);
        }
    }

    {
        // Analytic shapes ride the rect pipeline: the instance carries the
        // kind, the angle and the stroke width, and the fragment shader picks
        // the distance function. A line at 37° costs what a rect costs.
        const ShapePaint& paint_shape = node.shape_paint;
        const bool line = paint_shape.kind == ShapeKind::Line;
        const bool underline = paint_shape.kind == ShapeKind::Underline;
        const Color stroke = line ? colors::transparent : paint_shape.stroke;
        const Color body = line && !paint_shape.fill.visible() ? paint_shape.stroke
                                                               : paint_shape.fill;
        if (box.w > 0.0f && box.h > 0.0f &&
            (body.visible() || stroke.visible()) &&
            (!m_partial || damage_intersects(box))) {
            if (paint_shape.kind == ShapeKind::Polygon && !paint_shape.points.empty()) {
                // Freeform polygon: bezier-rounded outline triangulated to
                // the tri pipeline (same routine as bezier selection).
                std::vector<BezierPt> verts;
                verts.reserve(paint_shape.points.size());
                for (const auto& pt : paint_shape.points)
                    verts.push_back({box.x + pt[0], box.y + pt[1]});
                emit_filled_polygon(verts, paint_shape.corner_radius,
                                    body.r / 255.0f, body.g / 255.0f,
                                    body.b / 255.0f, (body.a / 255.0f) * op,
                                    clip, has_clip, tris);
            } else {
            RectInstance instance{};
            instance.rect[0] = box.x;
            instance.rect[1] = box.y;
            instance.rect[2] = box.w;
            instance.rect[3] = box.h;
            const bool stroke_only = line || underline;
            instance.radius[0] = stroke_only ? 0.0f : paint_style.radius.tl;
            instance.radius[1] = stroke_only ? 0.0f : paint_style.radius.tr;
            instance.radius[2] = stroke_only ? 0.0f : paint_style.radius.br;
            instance.radius[3] = stroke_only ? 0.0f : paint_style.radius.bl;
            instance.params[0] =
                (line || underline) ? 0.0f : paint_shape.thickness;
            instance.shape[0] = static_cast<float>(int(paint_shape.kind));
            // Underline uses shape.y as its stroke width; shape.w carries the
            // pattern (the public UnderlineStyle value).
            instance.shape[1] = line   ? paint_shape.thickness * 0.5f
                                : underline ? paint_shape.thickness
                                            : paint_style.superellipse;
            instance.shape[2] = paint_shape.angle * 3.14159265358979323846f / 180.0f;
            instance.shape[3] = static_cast<float>(paint_shape.sides);
            write_color(instance.color, body, op);
            write_color(instance.border_color, stroke, op);
            write_clip(instance.clip, clip, has_clip);
            rects.push_back(instance);
            }
        }
    }

    if (!node.icon_svg.empty()) {
        // First icon of the session creates the atlas; apps without icons
        // never allocate its 4 MB RGBA texture.
        ensure_icon_atlas();
        const float inner_x = box.x + paint_style.padding.left + paint_style.border_width;
        const float inner_y = box.y + paint_style.padding.top + paint_style.border_width;
        const float inner_w =
            std::max(0.0f, box.w - paint_style.padding.left - paint_style.padding.right -
                               paint_style.border_width * 2.0f);
        const float inner_h =
            std::max(0.0f, box.h - paint_style.padding.top - paint_style.padding.bottom -
                               paint_style.border_width * 2.0f);

        if (const IconAtlas::Entry* entry =
                m_icon_atlas.ensure(node.icon_svg, inner_w, inner_h, scale, node.icon_hash_a,
                                    node.icon_hash_b);
            entry && entry->w > 0.0f && entry->h > 0.0f) {
            const Color tint = node.icon_tinted ? node.icon_tint : colors::white;
            ImageInstance instance{};
            // A stretch icon fills its box; the sampler scales the atlas
            // texture (fine for smooth art like the theme swatches).
            const float draw_w = paint_style.icon_stretch ? inner_w : entry->w;
            const float draw_h = paint_style.icon_stretch ? inner_h : entry->h;
            // Icons are sampled with a linear filter. Place them on physical
            // pixel boundaries so the atlas texels map 1:1 to screen pixels.
            instance.rect[0] = snap_pixel(inner_x + (inner_w - draw_w) * 0.5f, scale);
            instance.rect[1] = snap_pixel(inner_y + (inner_h - draw_h) * 0.5f, scale);
            instance.rect[2] = draw_w;
            instance.rect[3] = draw_h;
            instance.uv[0] = entry->u0;
            instance.uv[1] = entry->v0;
            instance.uv[2] = entry->u1;
            instance.uv[3] = entry->v1;
            // Icons honor the node's corner radius like raster images do (a
            // full-width swatch needs the card's rounded top corners).
            instance.radius[0] = paint_style.radius.tl;
            instance.radius[1] = paint_style.radius.tr;
            instance.radius[2] = paint_style.radius.br;
            instance.radius[3] = paint_style.radius.bl;
            instance.tint[0] = float(tint.r) / 255.0f;
            instance.tint[1] = float(tint.g) / 255.0f;
            instance.tint[2] = float(tint.b) / 255.0f;
            instance.tint[3] = (float(tint.a) / 255.0f) * op;
            write_clip(instance.clip, clip, has_clip);
            images.push_back(instance);
        }
    }

    if (!node.image_path.empty()) {
        const float inner_x = box.x + paint_style.padding.left + paint_style.border_width;
        const float inner_y = box.y + paint_style.padding.top + paint_style.border_width;
        const float inner_w =
            std::max(0.0f, box.w - paint_style.padding.left - paint_style.padding.right -
                               paint_style.border_width * 2.0f);
        const float inner_h =
            std::max(0.0f, box.h - paint_style.padding.top - paint_style.padding.bottom -
                               paint_style.border_width * 2.0f);
        const ImageCache::Entry* entry = m_image_cache.ensure(node.image_path);
        const ImageCache::Frame* image_frame =
            entry ? m_image_cache.frame(*entry, now_seconds) : nullptr;
        if (image_frame && entry->width > 0 && entry->height > 0 && inner_w > 0.0f &&
            inner_h > 0.0f) {
            const float iw = float(entry->width);
            const float ih = float(entry->height);
            Rect draw{inner_x, inner_y, inner_w, inner_h};
            float u0 = 0.0f, v0 = 0.0f, u1 = 1.0f, v1 = 1.0f;

            if (node.image_fit == ImageFit::Contain) {
                const float fit = std::min(inner_w / iw, inner_h / ih);
                draw.w = iw * fit;
                draw.h = ih * fit;
                draw.x = inner_x + (inner_w - draw.w) * 0.5f;
                draw.y = inner_y + (inner_h - draw.h) * 0.5f;
            } else if (node.image_fit == ImageFit::Cover) {
                const float fit = std::max(inner_w / iw, inner_h / ih);
                const float visible_w = inner_w / fit;
                const float visible_h = inner_h / fit;
                u0 = (iw - visible_w) * 0.5f / iw;
                v0 = (ih - visible_h) * 0.5f / ih;
                u1 = 1.0f - u0;
                v1 = 1.0f - v0;
            }

            const float x0 = snap_pixel(draw.x, scale);
            const float y0 = snap_pixel(draw.y, scale);
            const float x1 = snap_pixel(draw.x + draw.w, scale);
            const float y1 = snap_pixel(draw.y + draw.h, scale);

            ImageInstance instance{};
            instance.rect[0] = x0;
            instance.rect[1] = y0;
            instance.rect[2] = std::max(0.0f, x1 - x0);
            instance.rect[3] = std::max(0.0f, y1 - y0);
            instance.uv[0] = u0;
            instance.uv[1] = v0;
            instance.uv[2] = u1;
            instance.uv[3] = v1;
            write_color(instance.tint, colors::white, op);
            const float image_inset = std::max(0.0f, paint_style.border_width);
            instance.radius[0] = std::max(0.0f, paint_style.radius.tl - image_inset);
            instance.radius[1] = std::max(0.0f, paint_style.radius.tr - image_inset);
            instance.radius[2] = std::max(0.0f, paint_style.radius.br - image_inset);
            instance.radius[3] = std::max(0.0f, paint_style.radius.bl - image_inset);
            write_clip(instance.clip, clip, has_clip);
            rasters.push_back(instance);
            raster_images.push_back(image_frame);
            {
                Rect& area = slot < 0 ? m_base_raster_area : m_layers[slot].raster_area;
                bool& pending =
                    slot < 0 ? m_base_raster_pending : m_layers[slot].raster_pending;
                const Rect drawn{x0, y0, x1 - x0, y1 - y0};
                if (!pending) {
                    area = drawn;
                } else {
                    const float ax1 = std::max(area.x + area.w, drawn.x + drawn.w);
                    const float ay1 = std::max(area.y + area.h, drawn.y + drawn.h);
                    area.x = std::min(area.x, drawn.x);
                    area.y = std::min(area.y, drawn.y);
                    area.w = ax1 - area.x;
                    area.h = ay1 - area.y;
                }
                pending = true;
            }
            if (entry->animated()) {
                m_next_animation_time =
                    std::min(m_next_animation_time,
                             m_image_cache.next_frame_time(*entry, now_seconds));
            }
        }
    }

    if (node.kind == NodeKind::Text && (!node.text.empty() || node.editable)) {
        txt::TextProps props =
            txt::props_from_style(style, node.resolved_font_size, node.text);
        props.runs = node.runs;
        const float inner_w = std::max(
            0.0f, box.w - style.padding.left - style.padding.right - style.border_width * 2.0f);

        const txt::Layout& layout =
            cached_text(frame, id, node.font, props, node.text, inner_w);
        const float base_x = box.x + style.padding.left + style.border_width +
                             style.text_offset_x;
        const float base_y = box.y + style.padding.top + style.border_width +
                             style.text_offset_y;
        const Color text_color = paint_style.text_color.visible()
                                     ? paint_style.text_color
                                     : node.resolved_text_color;

        TextRun plain_run;
        plain_run.weight = props.weight;
        auto run_at = [&](uint32_t index) -> const TextRun& {
            return index < props.runs.size() ? props.runs[index] : plain_run;
        };
        auto color_for = [&](const TextRun& run) {
            if (run.color.visible()) return run.color;
            if (run.link) return theme.primary;
            if (run.image) return theme.fg_muted;
            return text_color;
        };
        auto fill_rect = [&](float x, float y, float w, float h, Radius4 radius, Color color) {
            if (w <= 0.0f || h <= 0.0f || !color.visible()) return;
            if (m_partial && !damage_intersects(Rect{x, y, w, h})) return;
            RectInstance instance{};
            instance.rect[0] = x;
            instance.rect[1] = y;
            instance.rect[2] = w;
            instance.rect[3] = h;
            instance.radius[0] = radius.tl;
            instance.radius[1] = radius.tr;
            instance.radius[2] = radius.br;
            instance.radius[3] = radius.bl;
            instance.params[0] = 0.0f;
            write_color(instance.color, color, op);
            write_color(instance.border_color, colors::transparent, op);
            write_clip(instance.clip, clip, has_clip);
            rects.push_back(instance);
        };


        const TextSelection& selection = frame.selection();
        // ── Selection highlight as a single bezier-rounded polygon (Innerta style) ──
        struct SelBand { float left, right, top, bottom; };
        std::vector<SelBand> sel_bands;
        // Local byte range of a (possibly multi-node) selection on this
        // node: boundary nodes keep their covered slice, middle nodes are
        // covered whole (only when selectable, so editor glyphs under a
        // span treat their own selection model untouched).
        uint32_t sel_lo = 0, sel_hi = 0;
        bool in_selection = false;
        if (selection.active && !selection.empty() &&
            selection.anchor_node < frame.node_count() &&
            selection.focus_node < frame.node_count()) {
            const NodeId first = std::min(selection.anchor_node, selection.focus_node);
            const NodeId last = std::max(selection.anchor_node, selection.focus_node);
            if (id == first && id == last) {
                sel_lo = selection.start();
                sel_hi = selection.end();
                in_selection = true;
            } else if (id == first) {
                sel_lo = (selection.anchor_node == first) ? selection.anchor : selection.focus;
                sel_hi = UINT32_MAX;
                in_selection = true;
            } else if (id == last) {
                sel_lo = 0;
                sel_hi = (selection.anchor_node == last) ? selection.anchor : selection.focus;
                in_selection = true;
            } else if (id > first && id < last && node.text_selectable) {
                sel_lo = 0;
                sel_hi = UINT32_MAX;
                in_selection = true;
            }
        }
        if (in_selection) {
            for (size_t li = 0; li < layout.lines.size(); ++li) {
                const txt::Line& ln = layout.lines[li];
                if (ln.glyphs.empty()) continue;
                const uint32_t ls = ln.glyphs.front().byte;
                uint32_t le = layout.text_length;
                if (li + 1 < layout.lines.size() && !layout.lines[li + 1].glyphs.empty()) {
                    le = layout.lines[li + 1].glyphs.front().byte;
                }
                const uint32_t ss = sel_lo;
                const uint32_t se = sel_hi;
                if (!(se > ls && ss < le)) continue;
                auto bx = [&](uint32_t byte) {
                    for (const auto& g : ln.glyphs) if (g.byte >= byte) return g.x;
                    return ln.width;
                };
                float lrel = (ss <= ls) ? 0.0f : bx(ss);
                float rrel = (se >= le) ? ln.width : bx(se);
                if (rrel <= lrel) continue;
                float xoff = base_x;
                if (style.text_align == TextAlign::Center) xoff += (inner_w - ln.width) * 0.5f;
                else if (style.text_align == TextAlign::End) xoff += inner_w - ln.width;
                float top = base_y + float(li) * layout.line_height;
                sel_bands.push_back({ xoff + lrel, xoff + rrel, top, top + layout.line_height });
            }
        }

        if (!sel_bands.empty() && !node.selection_bezier) {
            // Normal selection (Rune): per-line rects with minimal 2px
            // corners and edges snapped to the device-pixel grid.
            Color sc = with_alpha(theme.primary, 0.15f);
            for (const auto& b : sel_bands) {
                const float x0 = snap_pixel(b.left, scale);
                const float y0 = snap_pixel(b.top, scale);
                fill_rect(x0, y0, snap_pixel(b.right, scale) - x0,
                          snap_pixel(b.bottom, scale) - y0,
                          Radius4{2.0f, 2.0f, 2.0f, 2.0f}, sc);
            }
            sel_bands.clear();
        }
        if (!sel_bands.empty() && node.selection_bezier && sel_bands.size() == 1) {
            Color sc = with_alpha(theme.primary, 0.15f);
            const auto& b = sel_bands[0];
            const float x0 = snap_pixel(b.left, scale);
            const float y0 = snap_pixel(b.top, scale);
            fill_rect(x0, y0, snap_pixel(b.right, scale) - x0,
                      snap_pixel(b.bottom, scale) - y0,
                      Radius4{4.0f, 4.0f, 4.0f, 4.0f}, sc);
            sel_bands.clear();
        }
        if (!sel_bands.empty()) {
            std::vector<BezierPt> verts;
            size_t N = sel_bands.size();
            for (size_t idx = 0; idx < N; ++idx) {
                if (idx == 0) verts.push_back({sel_bands[0].left, sel_bands[0].top});
                verts.push_back({sel_bands[idx].left, sel_bands[idx].bottom});
                if (idx + 1 < N) verts.push_back({sel_bands[idx + 1].left, sel_bands[idx].bottom});
            }
            for (size_t idx = N; idx > 0; --idx) {
                size_t iIdx = idx - 1;
                if (idx == N) verts.push_back({sel_bands[N - 1].right, sel_bands[N - 1].bottom});
                verts.push_back({sel_bands[iIdx].right, sel_bands[iIdx].top});
                if (iIdx > 0) verts.push_back({sel_bands[iIdx - 1].right, sel_bands[iIdx].top});
            }
            Color sc = with_alpha(theme.primary, 0.15f);
            emit_filled_polygon(verts, 4.0f, sc.r / 255.0f, sc.g / 255.0f,
                                sc.b / 255.0f, sc.a / 255.0f, clip, has_clip, tris);
        }
        const txt::CaretPosition caret_position = txt::caret_position(layout, node.caret);
        for (size_t i = 0; i < layout.lines.size(); ++i) {
            const txt::Line& line = layout.lines[i];
            float x = base_x;
            if (style.text_align == TextAlign::Center) {
                x += (inner_w - line.width) * 0.5f;
            } else if (style.text_align == TextAlign::End) {
                x += inner_w - line.width;
            }
            const float line_top = base_y + float(i) * layout.line_height;
            const float baseline = line_top + line.baseline;


            for (const auto& span : line.spans) {
                const TextRun& run = run_at(span.run);
                const Color color = color_for(run);
                // Solid run background: a terminal cell (square, full line
                // height) or any host that wants a rectangular highlight.
                if (run.background.visible()) {
                    const float radius = std::max(0.0f, run.background_radius);
                    fill_rect(x + span.x, line_top, span.width, layout.line_height,
                              Radius4{radius, radius, radius, radius}, run.background);
                }
                if (run.chip) {
                    const float h = std::max(0.0f, layout.line_height - 2.0f);
                    fill_rect(x + span.x, line_top + 1.0f, span.width + 4.0f, h,
                              Radius4{3.0f, 3.0f, 3.0f, 3.0f}, run.chip_color);
                }
                if (run.code && !run.chip) {
                    const float h = std::max(0.0f, layout.line_height - 2.0f);
                    fill_rect(x + span.x, line_top + 1.0f, span.width, h,
                              Radius4{std::min(4.0f, h * 0.5f), std::min(4.0f, h * 0.5f),
                                      std::min(4.0f, h * 0.5f), std::min(4.0f, h * 0.5f)},
                              theme.surface_alt);
                }
                if ((run.link && !run.chip) || run.underline) {
                    fill_rect(x + span.x, baseline + 1.5f, span.width, 1.25f,
                              Radius4{0.5f, 0.5f, 0.5f, 0.5f}, color);
                }
                if (run.strikethrough) {
                    fill_rect(x + span.x, baseline - props.size * 0.32f, span.width, 1.25f,
                              Radius4{0.5f, 0.5f, 0.5f, 0.5f}, color);
                }
            }

            for (const auto& glyph : line.glyphs) {
                const TextRun& run = run_at(glyph.run);
                // Subpixel positioning (GPUI/Chromium): the pen x is split into
                // an integer device-pixel origin plus a fractional part
                // quantized to 4 variants. The glyph is rasterized for that
                // exact offset and blitted on the pixel grid, so advances stay
                // fractional and every stem keeps its true shape instead of
                // being snapped per glyph (uneven spacing) or resampled
                // (blur).
                constexpr int kBins = 4;
                const float device_x = (x + glyph.x) * scale;
                float origin_x = std::floor(device_x);
                int bin = int(std::lround((device_x - origin_x) * float(kBins)));
                if (bin >= kBins) { origin_x += 1.0f; bin = 0; }
                // A glyph shaped by a fallback face (Hebrew, Arabic) comes
                // from that face's atlas, not the run font's.
                const txt::FontId glyph_font =
                    glyph.font != txt::kInvalidFont ? glyph.font : node.font;
                const GlyphAtlas::Entry* entry = m_atlas.ensure(
                    glyph_font, glyph.glyph, props.size, scale, run.weight, run.italic,
                    float(bin) / float(kBins));
                if (!entry || entry->w <= 0.0f || entry->h <= 0.0f) continue;

                GlyphInstance instance{};
                // Bitmap origin is an integer device pixel; the subpixel shift
                // already lives inside the rasterized bitmap (bearing).
                instance.rect[0] = origin_x / scale + entry->bx;
                instance.rect[1] = snap_pixel(baseline - entry->by, scale);
                instance.rect[2] = entry->w;
                instance.rect[3] = entry->h;
                instance.uv[0] = entry->u0;
                instance.uv[1] = entry->v0;
                instance.uv[2] = entry->u1;
                instance.uv[3] = entry->v1;
                write_color(instance.color, color_for(run), op);
                write_clip(instance.clip, clip, has_clip);
                instance.params[0] = entry->color ? 1.0f : 0.0f;
                glyphs.push_back(instance);
            }

            if (node.editable && node.focused && frame.caret_visible() &&
                i == caret_position.line) {
                const float caret_w = 1.0f;
                const float caret_h = std::max(1.0f, layout.line_height - 4.0f);
                const float caret_x = snap_pixel(x + caret_position.x, scale);
                const float caret_y = snap_pixel(line_top + 2.0f, scale);
                fill_rect(caret_x, caret_y, caret_w, caret_h, Radius4{}, text_color);
            }
        }

        // An empty focused input has no lines, but still needs a visible caret.
        if (layout.lines.empty() && node.editable && node.focused && frame.caret_visible()) {
            const float caret_w = 1.0f;
            const float caret_h = std::max(1.0f, props.size * 1.2f - 4.0f);
            const float caret_x = snap_pixel(base_x, scale);
            const float caret_y = snap_pixel(base_y + 2.0f, scale);
            fill_rect(caret_x, caret_y, caret_w, caret_h, Radius4{}, text_color);
        }
    }

    Rect child_clip = clip;
    bool child_has_clip = has_clip;
    if (style.clip ||
        (style.scroll.enabled && (node.scroll_max > 0.0f || node.scroll_max_x > 0.0f))) {
        const float csx = snap_pixel(box.x, scale);
        const float csy = snap_pixel(box.y, scale);
        const float cex = snap_pixel(box.x + box.w, scale);
        const float cey = snap_pixel(box.y + box.h, scale);
        const Rect snapped_box{csx, csy, std::max(0.0f, cex - csx),
                               std::max(0.0f, cey - csy)};
        child_clip = has_clip ? intersect_rect(clip, snapped_box) : snapped_box;
        child_has_clip = true;
    }

    if (!child_has_clip || (child_clip.w > 0.0f && child_clip.h > 0.0f)) {
        bool layered_order = false;
        for (const NodeId child : node.children) {
            if (frame.node(child).style.index != 0) {
                layered_order = true;
                break;
            }
        }
        if (!layered_order) {
            for (const NodeId child : node.children) {
                // Skip subtrees that are entirely outside the (scrolled) clip
                // without even entering paint(): this is what keeps long lists
                // cheap while scrolling.
                if (child_has_clip) {
                    const Rect& cr = frame.node(child).rect;
                    if (cr.x + cr.w <= child_clip.x || cr.x >= child_clip.x + child_clip.w ||
                        cr.y + cr.h <= child_clip.y || cr.y >= child_clip.y + child_clip.h) {
                        continue;
                    }
                }
                paint(frame, child, op, scale, now_seconds, theme, slot, effective,
                      child_clip, child_has_clip, anim_dx + style.anim_offset_x,
                      anim_dy + style.anim_offset_y);
            }
        } else {
            // Siblings paint in ascending index order; equal indexes keep the
            // order the component declared them in.
            std::vector<NodeId> ordered(node.children);
            std::stable_sort(ordered.begin(), ordered.end(),
                             [&frame](NodeId a, NodeId b) {
                                 return frame.node(a).style.index <
                                        frame.node(b).style.index;
                             });
            for (const NodeId child : ordered) {
                if (child_has_clip) {
                    const Rect& cr = frame.node(child).rect;
                    if (cr.x + cr.w <= child_clip.x || cr.x >= child_clip.x + child_clip.w ||
                        cr.y + cr.h <= child_clip.y || cr.y >= child_clip.y + child_clip.h) {
                        continue;
                    }
                }
                paint(frame, child, op, scale, now_seconds, theme, slot, effective,
                      child_clip, child_has_clip, anim_dx + style.anim_offset_x,
                      anim_dy + style.anim_offset_y);
            }
        }
    }

    // Grain/dither post-content barrier: everything this node owns is already
    // in the scene (background, text, children), so capturing this region and
    // writing it back with noise reaches the node's own pixels. The barrier
    // sits before the scrollbars and before later siblings, which stay crisp.
    if (grain_post && on_screen(box)) {
        const Rect visible = has_clip ? intersect_rect(box, clip) : box;
        if (visible.w > 0.0f && visible.h > 0.0f) {
            BlurOp op{};
            op.rect[0] = visible.x;
            op.rect[1] = visible.y;
            op.rect[2] = visible.w;
            op.rect[3] = visible.h;
            op.node[0] = box.x;
            op.node[1] = box.y;
            op.node[2] = box.w;
            op.node[3] = box.h;
            op.kind = EffectKind::Grain;
            op.radius[0] = paint_style.radius.tl;
            op.radius[1] = paint_style.radius.tr;
            op.radius[2] = paint_style.radius.br;
            op.radius[3] = paint_style.radius.bl;
            op.mask_top = paint_style.effect.mask_top;
            op.mask_bottom = paint_style.effect.mask_bottom;
            op.grain = paint_style.effect.grain;
            op.grain_time = float(now_seconds) * op.grain.speed;
            op.surface = m_paint_surface;
            if (op.grain.speed > 0.0f) {
                // The host watches next_animation_time() and repaints; grain
                // runs at 30 Hz, enough for film noise and cheaper than the
                // display refresh.
                m_next_animation_time =
                    std::min(m_next_animation_time, now_seconds + 1.0 / 30.0);
            }
            if (has_clip) {
                op.clip[0] = clip.x;
                op.clip[1] = clip.y;
                op.clip[2] = clip.w;
                op.clip[3] = clip.h;
            }
            op.rects = rects.size();
            op.glyphs = glyphs.size();
            op.images = images.size();
            op.rasters = rasters.size();
            op.tris = tris.size();
            bench::counters().blur_ops += 1;
            blurs.push_back(op);
        }
    }

    // Border beam: a conic gradient + travelling arc over the node's outline,
    // plus an outer glow. No capture: the quad is expanded by the glow and
    // the shader masks the ring and the soft falloff. It sits before the
    // scrollbars and later siblings, like grain.
    if (beam_post && on_screen(box)) {
        BorderBeam beam = paint_style.effect.border_beam;
        if (!beam.from.visible()) beam.from = theme.primary;
        if (!beam.to.visible()) beam.to = mix(theme.primary, theme.fg, 0.55f);
        const float pad = std::max(0.0f, beam.width) +
                          std::max(0.0f, beam.glow) * 3.0f + 2.0f;
        const Rect grown{box.x - pad, box.y - pad, box.w + pad * 2.0f,
                         box.h + pad * 2.0f};
        const Rect visible = has_clip ? intersect_rect(grown, clip) : grown;
        if (visible.w > 0.0f && visible.h > 0.0f) {
            BlurOp op{};
            op.rect[0] = visible.x;
            op.rect[1] = visible.y;
            op.rect[2] = visible.w;
            op.rect[3] = visible.h;
            op.node[0] = box.x;
            op.node[1] = box.y;
            op.node[2] = box.w;
            op.node[3] = box.h;
            op.kind = EffectKind::BorderBeam;
            op.radius[0] = paint_style.radius.tl;
            op.radius[1] = paint_style.radius.tr;
            op.radius[2] = paint_style.radius.br;
            op.radius[3] = paint_style.radius.bl;
            op.border_beam = beam;
            op.beam_time = float(now_seconds);
            if (beam.speed > 0.0f) {
                // A moving beam wants a smoother cadence than grain's 30 Hz.
                m_next_animation_time =
                    std::min(m_next_animation_time, now_seconds + 1.0 / 60.0);
            }
            if (has_clip) {
                op.clip[0] = clip.x;
                op.clip[1] = clip.y;
                op.clip[2] = clip.w;
                op.clip[3] = clip.h;
            }
            op.rects = rects.size();
            op.glyphs = glyphs.size();
            op.images = images.size();
            op.rasters = rasters.size();
            op.tris = tris.size();
            bench::counters().blur_ops += 1;
            blurs.push_back(op);
        }
    }

    // Scrollbars are painted after their content, but stay inside the ancestor
    // clip so a scrollbar can never escape a parent scrolling viewport.
    const bool reveal_hover =
        bamboo::scroll::resolve_reveal_on_container_hover(style.scroll.reveal);
    if (style.scroll.enabled && node.scrollbar_visible &&
        (style.scroll.mode != ScrollbarMode::Hover || node.scrollbar_hovered) &&
        (!reveal_hover || node.scroll_container_hovered || node.scrollbar_hovered) &&
        node.scrollbar_track.h > 0.0f) {
        const Rect& track = node.scrollbar_track;
        const float max_w = std::max(1.0f, track.w);
        const float base_w = std::min(std::max(1.0f, style.scroll.width), max_w);
        const float bar_w = std::min(node.scrollbar_hovered
                                         ? std::max(base_w, style.scroll.hover_width)
                                         : base_w,
                                     max_w);
        const float x = style.scroll.side == ScrollbarSide::Right
                            ? track.x + track.w - bar_w
                            : track.x;
        const float capsule = bar_w * 0.5f;
        const float track_radius = style.scroll.radius < 0.0f
                                       ? capsule
                                       : std::min(style.scroll.radius,
                                                  std::min(capsule, track.h * 0.5f));
        const float thumb_h = std::min(node.scrollbar_thumb.h, track.h);
        const float thumb_radius = style.scroll.radius < 0.0f
                                       ? capsule
                                       : std::min(style.scroll.radius,
                                                  std::min(capsule, thumb_h * 0.5f));
        if (style.scroll.track_color.visible()) {
            fill(Rect{x, track.y, bar_w, track.h}, Radius4{track_radius, track_radius,
                                                           track_radius, track_radius},
                 style.scroll.track_color, colors::transparent, 0.0f);
        }
        const Color thumb_color =
            style.scroll.thumb_color.visible()
                ? style.scroll.thumb_color
                : with_alpha(theme.fg_muted, node.scrollbar_hovered ? 0.95f : 0.65f);
        fill(Rect{x, node.scrollbar_thumb.y, bar_w, thumb_h},
             Radius4{thumb_radius, thumb_radius, thumb_radius, thumb_radius}, thumb_color,
             colors::transparent, 0.0f);
    }

    // The horizontal bar is the same capsule rotated ninety degrees, painted
    // in the lane the layout reserved at the bottom of the viewport.
    const bool reveal_hover_x =
        bamboo::scroll::resolve_reveal_on_container_hover(style.scroll.reveal);
    if (style.scroll.enabled && node.scrollbar_x_visible &&
        (style.scroll.mode != ScrollbarMode::Hover || node.scrollbar_x_hovered) &&
        (!reveal_hover_x || node.scroll_container_hovered || node.scrollbar_x_hovered) &&
        node.scrollbar_x_track.w > 0.0f) {
        const Rect& track = node.scrollbar_x_track;
        const float max_h = std::max(1.0f, track.h);
        const float base_h = std::min(std::max(1.0f, style.scroll.width), max_h);
        const float bar_h = std::min(node.scrollbar_x_hovered
                                         ? std::max(base_h, style.scroll.hover_width)
                                         : base_h,
                                     max_h);
        const float y = track.y + track.h - bar_h;
        const float capsule = bar_h * 0.5f;
        const float track_radius = style.scroll.radius < 0.0f
                                       ? capsule
                                       : std::min(style.scroll.radius,
                                                  std::min(capsule, track.w * 0.5f));
        const float thumb_w = std::min(node.scrollbar_x_thumb.w, track.w);
        const float thumb_radius = style.scroll.radius < 0.0f
                                       ? capsule
                                       : std::min(style.scroll.radius,
                                                  std::min(capsule, thumb_w * 0.5f));
        if (style.scroll.track_color.visible()) {
            fill(Rect{track.x, y, track.w, bar_h},
                 Radius4{track_radius, track_radius, track_radius, track_radius},
                 style.scroll.track_color, colors::transparent, 0.0f);
        }
        const Color thumb_color =
            style.scroll.thumb_color.visible()
                ? style.scroll.thumb_color
                : with_alpha(theme.fg_muted, node.scrollbar_x_hovered ? 0.95f : 0.65f);
        fill(Rect{node.scrollbar_x_thumb.x, y, thumb_w, bar_h},
             Radius4{thumb_radius, thumb_radius, thumb_radius, thumb_radius}, thumb_color,
             colors::transparent, 0.0f);
    }
}

void Renderer::trim_memory() {
    m_retained = wgpu::Texture();
    m_retained_view = wgpu::TextureView();
    m_retained_w = m_retained_h = 0;
    m_retained_valid = false;
    m_scene = wgpu::Texture();
    m_scene_view = wgpu::TextureView();
    m_scene_w = m_scene_h = 0;
    m_blur_targets.clear();
    m_blur_cache.clear();

    auto recreate = [&](wgpu::Buffer& buffer, uint64_t& capacity, uint64_t size,
                        wgpu::BufferUsage usage) {
        if (capacity <= size) return;
        wgpu::BufferDescriptor desc{};
        desc.size = size;
        desc.usage = buffer_usage(usage, wgpu::BufferUsage::CopyDst);
        buffer = m_device.CreateBuffer(&desc);
        capacity = size;
    };
    recreate(m_rect_buffer, m_rect_capacity, kRectStride, wgpu::BufferUsage::Storage);
    recreate(m_glyph_buffer, m_glyph_capacity, kGlyphStride, wgpu::BufferUsage::Storage);
    recreate(m_image_buffer, m_image_capacity, kImageStride, wgpu::BufferUsage::Storage);
    recreate(m_tri_buffer, m_tri_capacity, 24 * 1024, wgpu::BufferUsage::Vertex);

    m_prev_snapshot.clear();
    m_prev_arena.clear();
    m_prev_global_hash = 0;
    m_image_cache.collect_garbage(0);
    m_atlas.release();
    m_icon_atlas.release();
    m_icon_atlas_ready = false;
#if defined(__linux__)
    // Release resident pages of driver/library mappings whose work is done
    // until next use (shader compiles, next frame after restore). These are
    // file-backed clean pages: the kernel faults them back from disk on
    // demand, so visuals are unaffected and idle PSS drops immediately.
    if (FILE* maps = std::fopen("/proc/self/maps", "r")) {
        char line[1024];
        while (std::fgets(line, sizeof(line), maps)) {
            unsigned long lo = 0, hi = 0;
            char perms[8] = {};
            if (std::sscanf(line, "%lx-%lx %7s", &lo, &hi, perms) != 3) continue;
            if (perms[1] == 'w') continue;
            if (!std::strstr(line, "libLLVM") && !std::strstr(line, "libvulkan") &&
                !std::strstr(line, "libnvidia") && !std::strstr(line, "libbamboo.so"))
                continue;
#ifdef MADV_PAGEOUT
            // PAGEOUT (not DONTNEED): clean file-backed pages are dropped and
            // re-faulted from the file on next access. DONTNEED would hand
            // back zero pages for private mappings, corrupting code/data.
            madvise(reinterpret_cast<void*>(lo), hi - lo, MADV_PAGEOUT);
#endif
        }
        std::fclose(maps);
    }
#endif
#if defined(__GLIBC__)
    malloc_trim(0);
#endif
}

void Renderer::prefetch_images(const Frame& frame) {
    std::unordered_set<std::string> seen;
    for (size_t i = 0; i < frame.node_count(); ++i) {
        const Node& node = frame.node(NodeId(i));
        if (node.image_path.empty()) continue;
        if (!seen.insert(node.image_path).second) continue;
        m_image_cache.prefetch(node.image_path);
    }
}

namespace {

template <class T>
void append_scalar(std::string& key, const T& value) {
    key.append(reinterpret_cast<const char*>(&value), sizeof(value));
}

void append_text(std::string& key, std::string_view text) {
    append_scalar(key, text.size());
    key.append(text.data(), text.size());
}

// Text shaping is the most expensive part of a rebuild. The per-node cache
// below only survives repaints: a rebuild bumps the frame generation and every
// label is shaped again even though its text and style did not change. This
// content cache keyed by the actual inputs keeps the result across rebuilds,
// so hover/selection/storage changes do not re-run HarfBuzz for the whole UI.
std::unordered_map<std::string, txt::Layout>& text_layout_cache() {
    static std::unordered_map<std::string, txt::Layout> cache;
    return cache;
}

std::string text_layout_key(uint32_t font, const txt::TextProps& props,
                            std::string_view text, float inner_w) {
    std::string key;
    key.reserve(64 + text.size());
    append_scalar(key, font);
    append_scalar(key, props.size);
    append_scalar(key, props.line_height);
    append_scalar(key, props.letter_spacing);
    append_scalar(key, props.cell_width);
    append_scalar(key, int(props.align));
    append_scalar(key, int(props.wrap));
    append_scalar(key, props.line_clamp);
    append_scalar(key, props.markdown);
    append_scalar(key, inner_w);
    append_text(key, text);
    append_scalar(key, props.runs.size());
    for (const TextRun& run : props.runs) {
        append_text(key, run.text);
        append_scalar(key, int(run.weight));
        append_scalar(key, run.italic);
        append_text(key, run.font_family);
        append_scalar(key, run.code);
        append_scalar(key, run.link);
        append_scalar(key, run.image);
        append_scalar(key, run.chip);
        append_scalar(key, int(run.chip_color.r) << 24 | int(run.chip_color.g) << 16 |
                                int(run.chip_color.b) << 8 | int(run.chip_color.a));
        append_scalar(key, int(run.background.r) << 24 | int(run.background.g) << 16 |
                                int(run.background.b) << 8 | int(run.background.a));
        append_scalar(key, run.background_radius);
    }
    return key;
}

} // namespace

const txt::Layout& Renderer::cached_text(const Frame& frame, NodeId id, uint32_t font,
                                         const txt::TextProps& props, std::string_view text,
                                         float inner_w) {
    const size_t want = size_t(id) + 1;
    if (m_text_cache.size() < want) {
        m_text_cache.resize(std::max(want, m_text_cache.size() * 2));
    }
    // Both cache levels key by the RESOLVED face, not the node's inherited
    // font: a default-family switch (theme font) must re-shape even
    // fixed-width text, whose width does not change with the family.
    const uint32_t resolved =
        txt::font_for_family_or_default(props.font_family, int(props.weight), false);
    const uint32_t key_font = resolved != txt::kInvalidFont ? resolved : font;
    TextCacheEntry& entry = m_text_cache[id];
    if (entry.generation == frame.generation() && entry.width == inner_w &&
        entry.font == key_font && entry.text == text) {
        return entry.layout;
    }

    auto& cache = text_layout_cache();
    // Bounded: filenames and search results are unbounded, but the working set
    // of a window is not. Dropping the map is safe: entries here are copies,
    // the per-node cache owns the Layout references used by the paint pass.
    // Evict half (not all) past the cap: clearing turned every frame after
    // the working set crossed it into a full re-shape frame.
    if (cache.size() >= 16384) {
        size_t remaining = cache.size() / 2;
        for (auto it = cache.begin(); remaining > 0 && it != cache.end();) {
            it = cache.erase(it);
            --remaining;
        }
    }
    std::string key = text_layout_key(key_font, props, text, inner_w);
    auto found = cache.find(key);
    if (found == cache.end()) {
        found = cache.emplace(std::move(key), txt::layout(font, props, text, inner_w)).first;
    }
    entry.layout = found->second;
    entry.generation = frame.generation();
    entry.width = inner_w;
    entry.font = key_font;
    entry.text.assign(text);
    return entry.layout;
}

void Renderer::render(const Frame& frame, const Theme& theme, const wgpu::TextureView& view,
                      float scale, double now_seconds) {
    // Keep cached raster textures within budget (LRU). Runs before the
    // paint walk, while no Entry pointers from a previous frame are live.
    m_image_cache.collect_garbage(64ull * 1024 * 1024);
    m_next_animation_time = std::numeric_limits<double>::infinity();
    if (!view) return;
    m_atlas.begin_frame();

    // Fingerprint of everything that can move pixels behind a blur barrier:
    // viewport size plus, per node, geometry, colors, text/run contents,
    // images/icons and paint-time state (scroll offsets, hover mix).
    // Content-based on purpose: the frame generation changes on every
    // rebuild, which would miss the blur cache even when the backdrop
    // pixels are identical (hover rebuilds, caret moves, same-content
    // rebuilds). When nothing under a barrier changed, the cached pyramid
    // result is reused and only the composite runs.
    {
        uint64_t key = 0xcbf29ce484222325ull;
        auto fold = [&key](const void* data, size_t bytes) {
            const uint8_t* p = static_cast<const uint8_t*>(data);
            for (size_t i = 0; i < bytes; ++i) {
                key ^= p[i];
                key *= 0x100000001b3ull;
            }
        };
        const float vw = frame.viewport().w;
        const float vh = frame.viewport().h;
        fold(&vw, sizeof(vw));
        fold(&vh, sizeof(vh));
        for (NodeId id = 0; id < frame.node_count(); ++id) {
            const Node& n = frame.node(id);
            const uint32_t kind = uint32_t(n.kind);
            fold(&kind, sizeof(kind));
            fold(&n.rect.x, sizeof(n.rect.x));
            fold(&n.rect.y, sizeof(n.rect.y));
            fold(&n.rect.w, sizeof(n.rect.w));
            fold(&n.rect.h, sizeof(n.rect.h));
            fold(&n.style.bg.r, sizeof(n.style.bg.r));
            fold(&n.style.bg.g, sizeof(n.style.bg.g));
            fold(&n.style.bg.b, sizeof(n.style.bg.b));
            fold(&n.style.bg.a, sizeof(n.style.bg.a));
            fold(&n.scroll_offset, sizeof(n.scroll_offset));
            fold(&n.scroll_offset_x, sizeof(n.scroll_offset_x));
            fold(&n.hover_mix, sizeof(n.hover_mix));
            if (!n.text.empty()) fold(n.text.data(), n.text.size());
            for (const TextRun& run : n.runs) {
                if (!run.text.empty()) fold(run.text.data(), run.text.size());
            }
            if (!n.image_path.empty()) fold(n.image_path.data(), n.image_path.size());
            if (!n.icon_svg.empty()) fold(n.icon_svg.data(), n.icon_svg.size());
        }
        m_frame_key = key;
        m_blur_op_index = 0;
    }

    // Partial-frame damage by structural path (not recycled index): node
    // identity is the DFS path (sibling index or key), signatures fold
    // every paint input. Changed paths damage their whole subtree rects
    // (old and new). Conservative fallbacks to a full repaint: blur
    // anywhere, retained size change, global state change (viewport,
    // caret blink, font generation, theme bg/fg), structural churn, or
    // damage covering most of the viewport.
    std::unordered_map<std::string_view, PrevEntry> cur_snapshot;
    std::deque<std::string> cur_arena;
    uint64_t global_hash = 0;
    int full_reason = 0;
    const auto snap_begin = std::chrono::steady_clock::now();
    {
        // Partial frames are on by default (BAMBOO_PARTIAL=0 disables):
        // unchanged subtrees stay in the retained texture and only damaged
        // rects are repainted/scissored. Verified pixel-identical against
        // full rendering (offline harness + windowed A/B at 800p/1080p).
        static const bool partial_enabled = [] {
            const char* e = std::getenv("BAMBOO_PARTIAL");
            return !e || std::atoi(e) != 0;
        }();
        bool blur_scan = false;
        const uint32_t phys_w =
            uint32_t(std::lround(frame.viewport().w * scale));
        const uint32_t phys_h =
            uint32_t(std::lround(frame.viewport().h * scale));
        if (partial_enabled) {
            auto mixb = [&](const void* ptr, size_t len) {
                const uint8_t* b = static_cast<const uint8_t*>(ptr);
                for (size_t i = 0; i < len; ++i) {
                    global_hash ^= b[i];
                    global_hash *= 1099511628211ull;
                }
            };
            const float gvw = frame.viewport().w;
            const float gvh = frame.viewport().h;
            mixb(&gvw, sizeof(gvw));
            mixb(&gvh, sizeof(gvh));
            const uint64_t fgen = txt::font_generation();
            mixb(&fgen, sizeof(fgen));
            const uint8_t cv = frame.caret_visible() ? 1 : 0;
            mixb(&cv, sizeof(cv));
            mixb(&theme.bg.r, 1);
            mixb(&theme.bg.g, 1);
            mixb(&theme.bg.b, 1);
            mixb(&theme.bg.a, 1);
            mixb(&theme.fg.r, 1);
            mixb(&theme.fg.g, 1);
            mixb(&theme.fg.b, 1);
            mixb(&theme.fg.a, 1);

            auto node_hash = [](const Node& n, uint32_t sel_kind, uint32_t sel_a,
                              uint32_t sel_b) {
                // Field list mirrors every paint input that can change this
                // node's output; combines are one multiply-free step per
                // scalar (the old byte-wise FNV loop cost ~60 calls/node).
                uint64_t h = 1469598103934665603ull;
                auto combine = [&](uint64_t v) {
                    h ^= v + 0x9e3779b97f4a7c15ull + (h << 6) + (h >> 2);
                };
                auto combinef = [&](float f) {
                    uint32_t u;
                    std::memcpy(&u, &f, sizeof(u));
                    combine(u);
                };
                auto combines = [&](std::string_view s) {
                    combine(s.size());
                    const uint8_t* ptr = reinterpret_cast<const uint8_t*>(s.data());
                    size_t len = s.size();
                    while (len >= 8) {
                        uint64_t w;
                        std::memcpy(&w, ptr, 8);
                        combine(w);
                        ptr += 8;
                        len -= 8;
                    }
                    uint64_t tail = 0;
                    for (size_t i = 0; i < len; ++i) tail = (tail << 8) | ptr[i];
                    combine(tail ^ (uint64_t(len) << 56));
                };
                auto combinec = [&](Color c) {
                    combine(uint64_t(c.r) | (uint64_t(c.g) << 8) |
                            (uint64_t(c.b) << 16) | (uint64_t(c.a) << 24));
                };
                combine(uint32_t(n.kind));
                combinef(n.rect.w);
                combinef(n.rect.h);
                combinec(n.style.bg);
                combinec(n.style.border_color);
                combinef(n.style.border_width);
                combinef(n.style.radius.tl);
                combinef(n.style.radius.tr);
                combinef(n.style.radius.br);
                combinef(n.style.radius.bl);
                combinef(n.style.opacity);
                combine(uint32_t(n.style.index));
                combine(n.style.clip ? 1 : 0);
                combinef(n.style.anim_offset_x);
                combinef(n.style.anim_offset_y);
                combinef(n.style.anim_scale);
                combines(n.style.font_family);
                combine(uint32_t(n.style.font_weight));
                combinec(n.style.text_color);
                combines(n.text);
                combine(uint64_t(n.runs.size()));
                for (const TextRun& run : n.runs) {
                    combines(run.text);
                    combine(uint32_t(run.weight));
                    combine(run.italic ? 1 : 0);
                    combinec(run.color);
                    if (run.link) combines(run.href);
                }
                combines(n.image_path);
                combines(n.icon_svg);
                combinec(n.icon_tint);
                combine(uint32_t(n.font));
                combinef(n.resolved_font_size);
                combinef(n.hover_mix);
                combine(n.hovered ? 1 : 0);
                if (n.has_hover_style) {
                    combinec(n.hover_style.bg);
                    combinec(n.hover_style.border_color);
                    combinef(n.hover_style.opacity);
                }
                combine(n.editable ? 1 : 0);
                combine(n.focused ? 1 : 0);
                combine(uint64_t(n.caret));
                combines(n.key);
                combine(uint64_t(n.children.size()));
                combine(uint32_t(n.shape_paint.kind));
                combinef(n.shape_paint.thickness);
                combinef(n.shape_paint.angle);
                combine(uint32_t(n.shape_paint.sides));
                combinec(n.shape_paint.fill);
                combinec(n.shape_paint.stroke);
                // Freeform points are geometry: a changed outline (e.g. an
                // editor selection morphing under a scroll) must change the
                // signature, or damage/translation reuse stale pixels.
                combinef(n.shape_paint.corner_radius);
                combine(uint64_t(n.shape_paint.points.size()));
                for (const auto& pt : n.shape_paint.points) {
                    combinef(pt[0]);
                    combinef(pt[1]);
                }
                combine(n.selection_bezier ? 1 : 0);
                combinef(n.style.superellipse);
                combine(n.style.scroll.enabled ? 1 : 0);
                if (n.style.scroll.enabled) {
                    combinec(n.style.scroll.thumb_color);
                    combinec(n.style.scroll.track_color);
                    combinef(n.style.scroll.width);
                    combinef(n.style.scroll.hover_width);
                }
                // Selection coverage is a paint input no node field carries
                // (read-only text keeps caret == 0 while selected): without
                // folding it in, damage never repaints a formed selection.
                combine(sel_kind);
                combine(sel_a);
                combine(sel_b);
                // Position folded in last (see pos_key): the rest of the
                // hash is invariant under pure translation of this node.
                return h ^ pos_key(n.rect.x, n.rect.y, n.scroll_offset_x,
                                   n.scroll_offset);
            };

            const auto snapw_begin = std::chrono::steady_clock::now();
            const TextSelection& fsel = frame.selection();
            cur_snapshot.reserve(frame.node_count() * 2);
            cur_arena.emplace_back();
            cur_arena.back().reserve(65536);
            auto arena_key = [&](const std::string& s) -> std::string_view {
                if (cur_arena.back().size() + s.size() > cur_arena.back().capacity()) {
                    cur_arena.emplace_back();
                    cur_arena.back().reserve(65536);
                }
                std::string& chunk = cur_arena.back();
                const size_t off = chunk.size();
                chunk.append(s);
                return std::string_view{chunk.data() + off, s.size()};
            };
            std::string scratch;
            uint32_t dfs_counter = 0;
            std::function<uint64_t(NodeId, float, float, const Rect&, bool)> walk =
                [&](NodeId id, float acc_dx, float acc_dy, const Rect& clip,
                    bool has_clip) -> uint64_t {
                    const uint32_t my_dfs = dfs_counter++;
                    const Node& n = frame.node(id);
                    // Any backdrop effect needs the whole scene: a partial
                    // frame only repaints damage and the effect would read the
                    // retained texture instead of the real backdrop.
                    if (n.style.effect.enabled() || n.hover_style.effect.enabled()) {
                        blur_scan = true;
                    }
                    Rect prect = n.rect;
                    if (n.style.anim_scale > 0.0f && n.style.anim_scale != 1.0f) {
                        const float cx = prect.x + prect.w * 0.5f;
                        const float cy = prect.y + prect.h * 0.5f;
                        prect.w *= n.style.anim_scale;
                        prect.h *= n.style.anim_scale;
                        prect.x = cx - prect.w * 0.5f;
                        prect.y = cy - prect.h * 0.5f;
                    }
                    prect.x += acc_dx + n.style.anim_offset_x;
                    prect.y += acc_dy + n.style.anim_offset_y;
                    // Mirror paint()'s child clip so the snapshot knows the
                    // effective visible region of every subtree.
                    Rect child_clip = clip;
                    bool child_has_clip = has_clip;
                    if (n.style.clip ||
                        (n.style.scroll.enabled &&
                         (n.scroll_max > 0.0f || n.scroll_max_x > 0.0f))) {
                        const float csx = snap_pixel(prect.x, scale);
                        const float csy = snap_pixel(prect.y, scale);
                        const float cex = snap_pixel(prect.x + prect.w, scale);
                        const float cey = snap_pixel(prect.y + prect.h, scale);
                        const Rect snapped_box{csx, csy, std::max(0.0f, cex - csx),
                                               std::max(0.0f, cey - csy)};
                        child_clip =
                            has_clip ? intersect_rect(clip, snapped_box) : snapped_box;
                        child_has_clip = true;
                    }
                    uint32_t sel_kind = 0, sel_a = 0, sel_b = 0;
                    if (fsel.active && !fsel.empty() &&
                        fsel.anchor_node < frame.node_count() &&
                        fsel.focus_node < frame.node_count()) {
                        const NodeId sfirst =
                            std::min(fsel.anchor_node, fsel.focus_node);
                        const NodeId slast = std::max(fsel.anchor_node, fsel.focus_node);
                        if (id == sfirst && id == slast) {
                            sel_kind = 1;
                            sel_a = fsel.start();
                            sel_b = fsel.end();
                        } else if (id == sfirst) {
                            sel_kind = 2;
                            sel_a = (fsel.anchor_node == sfirst) ? fsel.anchor : fsel.focus;
                        } else if (id == slast) {
                            sel_kind = 3;
                            sel_a = (fsel.anchor_node == slast) ? fsel.anchor : fsel.focus;
                        } else if (id > sfirst && id < slast && n.text_selectable) {
                            sel_kind = 4;
                        }
                    }
                    const uint64_t self_hash = node_hash(n, sel_kind, sel_a, sel_b);
                    uint64_t sub_hash = self_hash;
                    const size_t base = scratch.size();
                    for (size_t i = 0; i < n.children.size(); ++i) {
                        const Node& ch = frame.node(n.children[i]);
                        scratch.push_back('/');
                        if (ch.key.empty()) {
                            scratch.append(std::to_string(i));
                        } else {
                            scratch.push_back('#');
                            scratch.append(ch.key);
                        }
                        const uint64_t child_sub = walk(n.children[i],
                             acc_dx + n.style.anim_offset_x,
                             acc_dy + n.style.anim_offset_y,
                             child_clip, child_has_clip);
                        sub_hash ^= child_sub + 0x9e3779b97f4a7c15ull +
                                    (sub_hash << 6) + (sub_hash >> 2);
                        scratch.resize(base);
                    }
                    cur_snapshot.emplace(
                        arena_key(scratch),
                        PrevEntry{prect, self_hash, 0, sub_hash, id, my_dfs,
                                  n.rect.x, n.rect.y, n.scroll_offset_x,
                                  n.scroll_offset, child_clip, child_has_clip});
                    return sub_hash;
                };
            walk(frame.root(), 0.0f, 0.0f, Rect{}, false);
            bench::counters().snapshot_walk_ms +=
                std::chrono::duration<double, std::milli>(
                    std::chrono::steady_clock::now() - snapw_begin)
                    .count();
        }

        m_partial = false;
        m_translate_active = false;
        m_damage.clear();
        m_skip_ids.clear();
        m_damage_full = false;
        m_damage_cleared = false;
        m_damage_union = Rect{};
        if (partial_enabled && !blur_scan && !m_prev_had_blur && theme.bg.a == 255 &&
            phys_w > 0 && phys_h > 0) {
            if (!m_retained || m_retained_w != phys_w || m_retained_h != phys_h) {
                wgpu::TextureDescriptor desc{};
                desc.label = "bamboo retained frame";
                desc.usage = wgpu::TextureUsage::RenderAttachment |
                             wgpu::TextureUsage::TextureBinding |
                             wgpu::TextureUsage::CopyDst | wgpu::TextureUsage::CopySrc;
                desc.dimension = wgpu::TextureDimension::e2D;
                desc.size = {phys_w, phys_h, 1};
                desc.format = m_format;
                desc.mipLevelCount = 1;
                desc.sampleCount = 1;
                m_retained = m_device.CreateTexture(&desc);
                if (std::getenv("BAMBOO_DAMAGE_DEBUG")) {
                    std::fprintf(stderr, "[dmg] recreate retained %ux%u null=%d\n",
                                 phys_w, phys_h, m_retained ? 0 : 1);
                }
                m_retained_view = m_retained.CreateView();
                m_retained_w = phys_w;
                m_retained_h = phys_h;
                m_retained_valid = false;
            }
            const Rect full_rect{0.0f, 0.0f, frame.viewport().w, frame.viewport().h};
            if (!m_retained_valid) full_reason |= 1;
            if (global_hash != m_prev_global_hash) full_reason |= 2;
            if (m_prev_snapshot.empty()) full_reason |= 4;
            bool full = full_reason != 0;
            std::vector<Rect> changed;
            if (!full) {
                const size_t total =
                    std::max(cur_snapshot.size(), m_prev_snapshot.size());
                std::vector<std::string_view> changed_paths;
                const uint32_t gen = ++m_snapshot_gen;
                auto pi_of = [](const PrevEntry& e) {
                    return e.hash ^ pos_key(e.raw_x, e.raw_y, e.scroll_x, e.scroll_y);
                };
                // Scroll-translation candidate: a scroll container whose
                // paint is unchanged except scroll offset/position bits.
                const PrevEntry* cand = nullptr;
                const PrevEntry* cand_prev = nullptr;
                std::string_view cand_path;
                bool cand_multi = false;
                for (auto& [path, entry] : cur_snapshot) {
                    const auto it = m_prev_snapshot.find(path);
                    if (it == m_prev_snapshot.end()) {
                        changed_paths.push_back(path);
                    } else {
                        it->second.stamp = gen;
                        entry.prev_match = &it->second;
                        if (!cand_multi && pi_of(entry) == pi_of(it->second) &&
                            (entry.scroll_x != it->second.scroll_x ||
                             entry.scroll_y != it->second.scroll_y) &&
                            entry.rect.x == it->second.rect.x &&
                            entry.rect.y == it->second.rect.y &&
                            entry.rect.w == it->second.rect.w &&
                            entry.rect.h == it->second.rect.h &&
                            frame.node(entry.node_id).style.scroll.enabled) {
                            if (cand) {
                                cand_multi = true;
                            } else {
                                cand = &entry;
                                cand_prev = &it->second;
                                cand_path = path;
                            }
                        }
                        if (it->second.hash != entry.hash) {
                            changed_paths.push_back(path);
                        } else if (it->second.sub_hash == entry.sub_hash) {
                            m_skip_ids.insert(entry.node_id);
                        }
                    }
                }
                for (const auto& [path, entry] : m_prev_snapshot) {
                    if (entry.stamp != gen) changed_paths.push_back(path);
                }
                // Scroll-translated retained reuse: every change lives
                // under one scroll container whose content shifted by the
                // same integer device-pixel delta. Copy the retained
                // region shifted (via the scene texture) and repaint only
                // the exposed strips + scrollbar tracks. Any doubt aborts
                // to the regular damage path below.
                std::vector<Rect> translation_damage;
                bool use_translation = false;
                if (cand && !cand_multi && !changed_paths.empty() && scale > 0.0f &&
                    std::floor(scale) == scale) {
                    auto path_under = [](std::string_view pth, std::string_view anc) {
                        if (pth == anc) return true;
                        if (anc.empty()) return pth.size() > 1 && pth.front() == '/';
                        return pth.size() > anc.size() + 1 && pth[anc.size()] == '/' &&
                               pth.compare(0, anc.size(), anc) == 0;
                    };
                    auto inflate1 = [](Rect r) {
                        r.x -= 1.0f;
                        r.y -= 1.0f;
                        r.w += 2.0f;
                        r.h += 2.0f;
                        return r;
                    };
                    auto overlaps = [](const Rect& a, const Rect& b) {
                        return a.w > 0.0f && a.h > 0.0f && b.w > 0.0f && b.h > 0.0f &&
                               a.x < b.x + b.w && b.x < a.x + a.w && a.y < b.y + b.h &&
                               b.y < a.y + a.h;
                    };
                    const float cdx = cand_prev->scroll_x - cand->scroll_x;
                    const float cdy = cand_prev->scroll_y - cand->scroll_y;
                    const double sdx = double(cdx) * scale;
                    const double sdy = double(cdy) * scale;
                    const long long pdx = std::llround(sdx);
                    const long long pdy = std::llround(sdy);
                    bool ok = (cdx != 0.0f || cdy != 0.0f) &&
                              std::abs(sdx - double(pdx)) < 1e-3 &&
                              std::abs(sdy - double(pdy)) < 1e-3;
                    const Rect region =
                        cand->has_child_clip ? cand->child_clip : cand->rect;
                    bool have_d = false;
                    float udx = 0.0f, udy = 0.0f;
                    // Later painters overlapping the region are not copied
                    // blindly: their intersection is added to the damage
                    // repainted after the shifted copy lands.
                    std::vector<Rect> later_overlap;
                    // Entries painting before the container are covered by
                    // its background; only later painters (or any overlap
                    // under a translucent background) would be smeared.
                    const Node& cand_node = frame.node(cand->node_id);
                    const Style& cand_style = cand_node.style;
                    const bool cand_bg_opaque =
                        (cand_style.bg.a == 255 ||
                         (cand_style.gradient.enabled &&
                          cand_style.gradient.from.a == 255 &&
                          cand_style.gradient.to.a == 255)) &&
                        (!cand_node.has_hover_style || cand_node.hover_mix == 0.0f ||
                         cand_node.hover_style.bg.a == 255);
                    if (ok) {
                        for (const auto& [path, entry] : cur_snapshot) {
                            const bool under_c =
                                path != cand_path && path_under(path, cand_path);
                            if (!under_c) {
                                if (entry.node_id != cand->node_id &&
                                    overlaps(entry.rect, region)) {
                                    if (entry.dfs_index > cand->dfs_index) {
                                        later_overlap.push_back(
                                            intersect_rect(entry.rect, region));
                                        // The retained scene was copied by the
                                        // scroll delta. An overlay that stays
                                        // in window space (context menu, toast)
                                        // also left a copy of its old pixels at
                                        // rect + delta; clear that ghost too or
                                        // it survives until the gesture ends.
                                        const Rect ghost{
                                            entry.rect.x + cdx,
                                            entry.rect.y + cdy,
                                            entry.rect.w, entry.rect.h};
                                        later_overlap.push_back(
                                            intersect_rect(inflate1(ghost), region));
                                    } else if (!cand_bg_opaque) {
                                        ok = false;
                                        break;
                                    }
                                }
                                continue;
                            }
                            const PrevEntry* pit = entry.prev_match;
                            if (!pit) {
                                ok = false;
                                break;
                            }
                            const float dx = entry.rect.x - pit->rect.x;
                            const float dy = entry.rect.y - pit->rect.y;
                            if (!have_d) {
                                udx = dx;
                                udy = dy;
                                have_d = true;
                            } else if (std::abs(dx - udx) > 1e-4f ||
                                       std::abs(dy - udy) > 1e-4f) {
                                ok = false;
                                break;
                            }
                            if (pi_of(entry) != pi_of(*pit)) {
                                // Content changed under a uniform shift
                                // (hover, caret, a small edit): repaint this
                                // descendant (new and shifted-old rects)
                                // after the copy instead of aborting.
                                later_overlap.push_back(
                                    intersect_rect(inflate1(entry.rect), region));
                                const Rect prev_shifted{pit->rect.x + udx,
                                                        pit->rect.y + udy,
                                                        pit->rect.w,
                                                        pit->rect.h};
                                later_overlap.push_back(
                                    intersect_rect(inflate1(prev_shifted), region));
                            }
                        }
                    }
                    if (ok && (!have_d || std::abs(udx - cdx) > 1e-4f ||
                               std::abs(udy - cdy) > 1e-4f))
                        ok = false;
                    if (ok) {
                        for (const auto& [path, entry] : m_prev_snapshot) {
                            if (path != cand_path && path_under(path, cand_path) &&
                                !cur_snapshot.count(path)) {
                                ok = false;
                                break;
                            }
                        }
                    }
                    if (ok) {
                        for (const std::string_view cp : changed_paths) {
                            if (!path_under(cp, cand_path)) {
                                ok = false;
                                break;
                            }
                        }
                    }
                    if (ok) {
                        const Rect shifted{region.x + udx, region.y + udy, region.w,
                                           region.h};
                        const Rect valid = intersect_rect(region, shifted);
                        if (valid.w <= 0.0f || valid.h <= 0.0f) {
                            ok = false;
                        } else {
                            auto push_r = [&](Rect r) {
                                if (r.w > 0.0f && r.h > 0.0f)
                                    translation_damage.push_back(r);
                            };
                            if (valid.x > region.x)
                                push_r({region.x, region.y, valid.x - region.x, region.h});
                            if (valid.x + valid.w < region.x + region.w)
                                push_r({valid.x + valid.w, region.y,
                                        region.x + region.w - (valid.x + valid.w),
                                        region.h});
                            if (valid.y > region.y)
                                push_r({valid.x, region.y, valid.w,
                                        valid.y - region.y});
                            if (valid.y + valid.h < region.y + region.h)
                                push_r({valid.x, valid.y + valid.h, valid.w,
                                        region.y + region.h - (valid.y + valid.h)});
                            const Node& cn = frame.node(cand->node_id);
                            if (cn.scrollbar_track.w > 0.0f &&
                                cn.scrollbar_track.h > 0.0f)
                                translation_damage.push_back(cn.scrollbar_track);
                            if (cn.scrollbar_x_track.w > 0.0f &&
                                cn.scrollbar_x_track.h > 0.0f)
                                translation_damage.push_back(cn.scrollbar_x_track);
                            for (const Rect& r : later_overlap)
                                if (r.w > 0.0f && r.h > 0.0f)
                                    translation_damage.push_back(r);
                            float area = 0.0f;
                            for (const Rect& r : translation_damage) area += r.w * r.h;
                            const float total_area =
                                std::max(1.0f, frame.viewport().w * frame.viewport().h);
                            if (area > 0.6f * total_area) ok = false;
                        }
                    }
                    if (ok && ensure_scene(phys_w, phys_h)) {
                        const Rect shifted{region.x + udx, region.y + udy, region.w,
                                           region.h};
                        const Rect valid = intersect_rect(region, shifted);
                        const int64_t vx0 = int64_t(std::floor(valid.x * scale));
                        const int64_t vy0 = int64_t(std::floor(valid.y * scale));
                        const int64_t vx1 =
                            int64_t(std::ceil((valid.x + valid.w) * scale));
                        const int64_t vy1 =
                            int64_t(std::ceil((valid.y + valid.h) * scale));
                        const int64_t sx0 = vx0 - pdx, sy0 = vy0 - pdy;
                        const int64_t sx1 = vx1 - pdx, sy1 = vy1 - pdy;
                        if (vx0 >= 0 && vy0 >= 0 && vx1 <= int64_t(phys_w) &&
                            vy1 <= int64_t(phys_h) && sx0 >= 0 && sy0 >= 0 &&
                            sx1 <= int64_t(phys_w) && sy1 <= int64_t(phys_h) &&
                            vx1 > vx0 && vy1 > vy0) {
                            m_translate_active = true;
                            m_translate_src_x = uint32_t(sx0);
                            m_translate_src_y = uint32_t(sy0);
                            m_translate_dst_x = uint32_t(vx0);
                            m_translate_dst_y = uint32_t(vy0);
                            m_translate_w = uint32_t(vx1 - vx0);
                            m_translate_h = uint32_t(vy1 - vy0);
                            use_translation = true;
                            changed = translation_damage;
                            if (std::getenv("BAMBOO_DAMAGE_DEBUG")) {
                                std::fprintf(stderr,
                                             "[dmg] translate d=(%lld,%lld) valid=%lldx%lld exposed=%zu\n",
                                             pdx, pdy,
                                             static_cast<long long>(vx1 - vx0),
                                             static_cast<long long>(vy1 - vy0),
                                             translation_damage.size());
                            }
                        }
                    }
                }
                if (use_translation) {
                    // changed already holds the exposed strips.
                } else if (total > 0 && changed_paths.size() * 4 > total) {
                    full = true;
                    full_reason |= 8;
                } else {
                    auto inflated = [&](Rect r) {
                        r.x -= 1.0f;
                        r.y -= 1.0f;
                        r.w += 2.0f;
                        r.h += 2.0f;
                        const float x1 = std::max(0.0f, r.x);
                        const float y1 = std::max(0.0f, r.y);
                        const float x2 = std::min(frame.viewport().w, r.x + r.w);
                        const float y2 = std::min(frame.viewport().h, r.y + r.h);
                        return Rect{x1, y1, std::max(0.0f, x2 - x1), std::max(0.0f, y2 - y1)};
                    };
                    auto unite = [](const Rect& a2, const Rect& b2) {
                        const float x1 = std::min(a2.x, b2.x);
                        const float y1 = std::min(a2.y, b2.y);
                        const float x2 = std::max(a2.x + a2.w, b2.x + b2.w);
                        const float y2 = std::max(a2.y + a2.h, b2.y + b2.h);
                        return Rect{x1, y1, x2 - x1, y2 - y1};
                    };
                    // Single pass over both snapshots: an entry is damaged
                    // when it or any ancestor is a changed path. Walking
                    // ancestor prefixes against a hash set is O(depth) per
                    // entry instead of rescanning both maps per change.
                    // Few changes: linear prefix scan beats hashing ancestor
                    // substrings into a set. Many changes: hash-set walk.
                    const bool small_changed = changed_paths.size() <= 32;
                    std::unordered_set<std::string_view> changed_set;
                    if (!small_changed)
                        changed_set.insert(changed_paths.begin(), changed_paths.end());
                    auto under_str = [](std::string_view pth, std::string_view anc) {
                        if (pth == anc) return true;
                        if (anc.empty()) return pth.size() > 1 && pth.front() == '/';
                        return pth.size() > anc.size() + 1 && pth[anc.size()] == '/' &&
                               pth.compare(0, anc.size(), anc) == 0;
                    };
                    auto damaged = [&](std::string_view pth) {
                        if (small_changed) {
                            for (const std::string_view cp : changed_paths)
                                if (under_str(pth, cp)) return true;
                            return false;
                        }
                        if (changed_set.count(pth)) return true;
                        size_t end = pth.size();
                        while (end > 0) {
                            size_t pos = end;
                            while (pos > 0 && pth[pos - 1] != '/') --pos;
                            if (pos == 0) break;
                            // Ancestor prefix pth[0, pos-1); root is "".
                            if (changed_set.count(pth.substr(0, pos - 1))) return true;
                            end = pos - 1;
                        }
                        return false;
                    };
                    for (const auto& [pth, entry] : cur_snapshot) {
                        if (damaged(pth)) changed.push_back(inflated(entry.rect));
                    }
                    for (const auto& [pth, entry] : m_prev_snapshot) {
                        if (damaged(pth)) changed.push_back(inflated(entry.rect));
                    }
                    // Pairwise merging restarts its scan per union (quadratic
                    // with vector erases in between); past a few dozen rects
                    // the union below is cheaper and just as correct: damage
                    // rects may over-cover an area, never under-cover it.
                    if (changed.size() <= 64) {
                        bool again = true;
                        while (again) {
                            again = false;
                            for (size_t i = 0; i < changed.size() && !again; ++i) {
                                for (size_t j = i + 1; j < changed.size(); ++j) {
                                    const Rect& a2 = changed[i];
                                    const Rect& b2 = changed[j];
                                    if (a2.x < b2.x + b2.w && b2.x < a2.x + a2.w &&
                                        a2.y < b2.y + b2.h && b2.y < a2.y + a2.h) {
                                        changed[i] = unite(a2, b2);
                                        changed.erase(changed.begin() + long(j));
                                        again = true;
                                        break;
                                    }
                                }
                            }
                        }
                    }
                    if (changed.size() > 8) {
                        Rect all = changed.front();
                        for (const Rect& r : changed) all = unite(all, r);
                        changed.assign(1, all);
                    }
                    float area = 0.0f;
                    for (const Rect& r : changed) area += r.w * r.h;
                    const float total_area =
                        std::max(1.0f, frame.viewport().w * frame.viewport().h);
                    if (area > 0.6f * total_area) {
                        full = true;
                        full_reason |= 16;
                    }
                }
            }
            if (full) {
                m_damage.assign(1, full_rect);
                m_damage_full = true;
                m_damage_union = full_rect;
            } else {
                std::vector<Rect> filtered;
                for (const Rect& r : changed) {
                    const Rect c = intersect_rect(r, full_rect);
                    if (c.w > 0.0f && c.h > 0.0f) filtered.push_back(c);
                }
                changed = filtered;
                m_damage = changed;
                m_damage_union = full_rect;
                if (!changed.empty()) {
                    Rect u = changed.front();
                    for (const Rect& r : changed) {
                        const float x1 = std::min(u.x, r.x);
                        const float y1 = std::min(u.y, r.y);
                        const float x2 = std::max(u.x + u.w, r.x + r.w);
                        const float y2 = std::max(u.y + u.h, r.y + r.h);
                        u = Rect{x1, y1, x2 - x1, y2 - y1};
                    }
                    m_damage_union = u;
                }
            }
            m_partial = true;
        }
        if (std::getenv("BAMBOO_DAMAGE_DEBUG")) {
            static uint64_t dbg_frame = 0;
            float area = 0.0f;
            for (const Rect& r : m_damage) area += r.w * r.h;
            std::fprintf(stderr,
                         "[dmg] f=%llu partial=%d full=%d reason=%d rects=%zu area=%.3fm phys=%ux%u ret=%ux%u valid=%d nodes=%u vp=%.0fx%.0f\n",
                         static_cast<unsigned long long>(++dbg_frame),
                         m_partial ? 1 : 0, m_damage_full ? 1 : 0, full_reason, m_damage.size(),
                         double(area) / 1.0e6, phys_w, phys_h, m_retained_w,
                         m_retained_h, m_retained_valid ? 1 : 0,
                         unsigned(frame.node_count()), frame.viewport().w,
                         frame.viewport().h);
            for (size_t i = 0; i < m_damage.size() && i < 6; ++i) {
                const Rect& r = m_damage[i];
                std::fprintf(stderr, "[dmg]   rect%zu %.0f,%.0f %.0fx%.0f\n", i,
                             double(r.x), double(r.y), double(r.w), double(r.h));
            }
            std::fprintf(stderr, "[dmg]   union %.0f,%.0f %.0fx%.0f\n",
                         double(m_damage_union.x), double(m_damage_union.y),
                         double(m_damage_union.w), double(m_damage_union.h));
        }
        bench::counters().snapshot_ms +=
            std::chrono::duration<double, std::milli>(
                std::chrono::steady_clock::now() - snap_begin)
                .count();
    }

    m_rects.clear();
    m_glyphs.clear();
    m_tris.clear();
    m_images.clear();
    m_rasters.clear();
    m_raster_images.clear();
    m_base_blurs.clear();
    m_layers.clear();
    prefetch_images(frame);
    const auto paint_begin = std::chrono::steady_clock::now();
    m_paint_surface = Color{theme.bg.r, theme.bg.g, theme.bg.b, 255};
    m_base_raster_area = Rect{};
    m_base_raster_pending = false;
    m_pointer = frame.pointer();
    m_pointer_effects = false;
    paint(frame, frame.root(), 1.0f, scale, now_seconds, theme, -1, 0, Rect{}, false);
    bench::counters().paint_ms +=
        std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - paint_begin)
            .count();

    // One batched upload for every glyph/icon discovered during this paint.
    m_atlas.flush();
    if (m_icon_atlas_ready) m_icon_atlas.flush();

    std::vector<size_t> order(m_layers.size());
    for (size_t i = 0; i < order.size(); ++i) order[i] = i;
    std::stable_sort(order.begin(), order.end(), [&](size_t a, size_t b) {
        return m_layers[a].index < m_layers[b].index;
    });

    size_t total_rects = m_rects.size();
    size_t total_glyphs = m_glyphs.size();
    size_t total_images = m_images.size() + m_rasters.size();
    size_t total_tris = m_tris.size() / 6;
    for (const Layer& layer : m_layers) {
        total_rects += layer.rects.size();
        total_glyphs += layer.glyphs.size();
        total_images += layer.images.size() + layer.rasters.size();
        total_tris += layer.tris.size() / 6;
    }
    bench::counters().rects = total_rects;
    bench::counters().glyphs = total_glyphs;
    bench::counters().images = total_images;
    ensure_buffers(total_rects, total_glyphs, total_images, total_tris * 6);

    const float globals[4] = {frame.viewport().w, frame.viewport().h, 0.0f, 0.0f};
    m_queue.WriteBuffer(m_uniform, 0, globals, sizeof(globals));

    // Each paint group owns a contiguous slice of every instance buffer, so a
    // layer is drawn with one pass and the base keeps its usual batches.
    // Consecutive rects that are all plain opaque fills are drawn back to back
    // through the unblended pipeline; the run boundaries keep paint order, so
    // this can never reorder one instance against another.
    struct RectRun {
        size_t offset = 0;
        size_t count = 0;
        bool opaque = false;
    };
    struct Group {
        size_t rect_offset = 0, rect_count = 0;
        size_t glyph_offset = 0, glyph_count = 0;
        size_t icon_offset = 0, icon_count = 0;
        size_t raster_offset = 0, raster_count = 0;
        size_t tri_offset = 0, tri_count = 0;
        std::vector<BlurOp> blurs;
        std::vector<RectRun> runs;
        [[nodiscard]] bool empty() const {
            return rect_count == 0 && glyph_count == 0 && icon_count == 0 &&
                   raster_count == 0;
        }
    };
    std::vector<Group> groups;
    std::vector<const std::vector<ImageInstance>*> group_rasters;
    std::vector<const std::vector<const ImageCache::Frame*>*> group_raster_images;
    groups.reserve(1 + m_layers.size());
    group_rasters.reserve(1 + m_layers.size());
    group_raster_images.reserve(1 + m_layers.size());

    // Mirrors is_simple() in rect.wgsl: the shader only skips the SDF when the
    // instance is a plain fully opaque rectangle, and only that case may skip
    // blending without changing a pixel.
    auto is_opaque = [](const RectInstance& inst) {
        if (inst.shape[0] > 0.5f || inst.params[0] > 0.0f) return false;
        if (inst.params[2] > 0.0f) return false;
        if (inst.color[3] < 0.999f) return false;
        return inst.radius[0] <= 0.0f && inst.radius[1] <= 0.0f &&
               inst.radius[2] <= 0.0f && inst.radius[3] <= 0.0f;
    };

    size_t rect_offset = 0;
    size_t glyph_offset = 0;
    size_t image_offset = 0;
    size_t tri_offset = 0;
    auto upload_group = [&](const std::vector<RectInstance>& rects,
                            const std::vector<GlyphInstance>& glyphs,
                            const std::vector<ImageInstance>& images,
                            const std::vector<ImageInstance>& rasters,
                            const std::vector<const ImageCache::Frame*>& raster_images,
                            const std::vector<float>& tris,
                            const std::vector<BlurOp>& blurs) {
        Group group{};
        group.blurs = blurs;
        group.rect_offset = rect_offset;
        group.rect_count = rects.size();
        group.glyph_offset = glyph_offset;
        group.glyph_count = glyphs.size();
        group.icon_offset = image_offset;
        group.icon_count = images.size();
        group.raster_offset = image_offset + images.size();
        group.raster_count = rasters.size();
        size_t i = 0;
        while (i < rects.size()) {
            const bool opaque = is_opaque(rects[i]);
            size_t j = i + 1;
            while (j < rects.size() && is_opaque(rects[j]) == opaque) ++j;
            group.runs.push_back(RectRun{rect_offset + i, j - i, opaque});
            i = j;
        }
        if (!rects.empty()) {
            m_queue.WriteBuffer(m_rect_buffer, rect_offset * kRectStride, rects.data(),
                                rects.size() * kRectStride);
        }
        if (!glyphs.empty()) {
            m_queue.WriteBuffer(m_glyph_buffer, glyph_offset * kGlyphStride, glyphs.data(),
                                glyphs.size() * kGlyphStride);
        }
        if (!images.empty()) {
            m_queue.WriteBuffer(m_image_buffer, image_offset * kImageStride, images.data(),
                                images.size() * kImageStride);
        }
        // Raster quads live in one contiguous slice, so a whole group of
        // images is a single upload instead of one write per picture.
        if (!rasters.empty()) {
            m_queue.WriteBuffer(m_image_buffer,
                                (image_offset + images.size()) * kImageStride,
                                rasters.data(), rasters.size() * kImageStride);
        }
        group.tri_offset = tri_offset;
        group.tri_count = tris.size() / 9;
        if (!tris.empty()) {
            m_queue.WriteBuffer(m_tri_buffer, tri_offset * 9 * sizeof(float),
                                tris.data(), tris.size() * sizeof(float));
        }
        rect_offset += rects.size();
        glyph_offset += glyphs.size();
        image_offset += images.size() + rasters.size();
        tri_offset += tris.size() / 9;
        groups.push_back(std::move(group));
        group_rasters.push_back(&rasters);
        group_raster_images.push_back(&raster_images);
    };

    upload_group(m_rects, m_glyphs, m_images, m_rasters, m_raster_images, m_tris,
                 m_base_blurs);
    for (const size_t slot : order) {
        const Layer& layer = m_layers[slot];
        upload_group(layer.rects, layer.glyphs, layer.images, layer.rasters,
                     layer.raster_images, layer.tris, layer.blurs);
    }

    wgpu::BindGroupEntry rect_entries[2]{};
    rect_entries[0].binding = 0;
    rect_entries[0].buffer = m_uniform;
    rect_entries[0].size = 16;
    rect_entries[1].binding = 1;
    rect_entries[1].buffer = m_rect_buffer;
    rect_entries[1].size = m_rect_capacity;

    wgpu::BindGroupDescriptor rect_bg_desc{};
    rect_bg_desc.layout = m_rect_layout;
    rect_bg_desc.entryCount = 2;
    rect_bg_desc.entries = rect_entries;
    const wgpu::BindGroup rect_bg = m_device.CreateBindGroup(&rect_bg_desc);

    wgpu::BindGroupEntry text_entries[4]{};
    text_entries[0].binding = 0;
    text_entries[0].buffer = m_uniform;
    text_entries[0].size = 16;
    text_entries[1].binding = 1;
    text_entries[1].buffer = m_glyph_buffer;
    text_entries[1].size = m_glyph_capacity;
    text_entries[2].binding = 2;
    text_entries[2].textureView = m_atlas.view();
    text_entries[3].binding = 3;
    text_entries[3].sampler = m_atlas.sampler();

    wgpu::BindGroupDescriptor text_bg_desc{};
    text_bg_desc.layout = m_text_layout;
    text_bg_desc.entryCount = 4;
    text_bg_desc.entries = text_entries;
    const wgpu::BindGroup text_bg = m_device.CreateBindGroup(&text_bg_desc);

    wgpu::BindGroupEntry image_entries[4]{};
    image_entries[0].binding = 0;
    image_entries[0].buffer = m_uniform;
    image_entries[0].size = 16;
    image_entries[1].binding = 1;
    image_entries[1].buffer = m_image_buffer;
    image_entries[1].size = m_image_capacity;
    image_entries[2].binding = 2;
    image_entries[2].textureView = m_icon_atlas.view();
    image_entries[3].binding = 3;
    image_entries[3].sampler = m_icon_atlas.sampler();

    // Only built when the icon atlas exists; every draw that uses it is
    // already gated on non-empty image lists, and painting an icon is what
    // makes the atlas ready.
    wgpu::BindGroup image_bg;
    if (m_icon_atlas_ready) {
        wgpu::BindGroupDescriptor image_bg_desc{};
        image_bg_desc.layout = m_image_layout;
        image_bg_desc.entryCount = 4;
        image_bg_desc.entries = image_entries;
        image_bg = m_device.CreateBindGroup(&image_bg_desc);
    }

    wgpu::BindGroupEntry tri_entries[1]{};
    tri_entries[0].binding = 0;
    tri_entries[0].buffer = m_uniform;
    tri_entries[0].size = 16;
    wgpu::BindGroupDescriptor tri_bg_desc{};
    tri_bg_desc.layout = m_tri_layout;
    tri_bg_desc.entryCount = 1;
    tri_bg_desc.entries = tri_entries;
    const wgpu::BindGroup tri_bg = m_device.CreateBindGroup(&tri_bg_desc);

    auto raster_bind_group = [&](const ImageCache::Frame& frame) {
        wgpu::BindGroupEntry entries[4]{};
        entries[0].binding = 0;
        entries[0].buffer = m_uniform;
        entries[0].size = 16;
        entries[1].binding = 1;
        entries[1].buffer = m_image_buffer;
        entries[1].size = m_image_capacity;
        entries[2].binding = 2;
        entries[2].textureView = frame.view;
        entries[3].binding = 3;
        entries[3].sampler = m_image_cache.sampler();

        wgpu::BindGroupDescriptor desc{};
        desc.layout = m_image_layout;
        desc.entryCount = 4;
        desc.entries = entries;
        return m_device.CreateBindGroup(&desc);
    };

    wgpu::CommandEncoder encoder = m_device.CreateCommandEncoder();

    // Scroll-translation reuse: bounce the valid retained region through
    // the scene texture (same-texture overlapping copies are not relied
    // on) and land it shifted; the paint passes below then repaint only
    // the exposed strips recorded in m_damage.
    if (m_partial && m_translate_active && m_scene && m_translate_w > 0 &&
        m_translate_h > 0) {
        wgpu::TexelCopyTextureInfo src{};
        src.texture = m_retained;
        src.origin = {m_translate_src_x, m_translate_src_y, 0};
        src.aspect = wgpu::TextureAspect::All;
        wgpu::TexelCopyTextureInfo dst{};
        dst.texture = m_scene;
        dst.aspect = wgpu::TextureAspect::All;
        wgpu::Extent3D ext{m_translate_w, m_translate_h, 1};
        encoder.CopyTextureToTexture(&src, &dst, &ext);
        src.texture = m_scene;
        src.origin = {0, 0, 0};
        dst.texture = m_retained;
        dst.origin = {m_translate_dst_x, m_translate_dst_y, 0};
        encoder.CopyTextureToTexture(&src, &dst, &ext);
    }

    // A blur barrier needs the frame as a texture: a render target cannot be
    // sampled while it is being written. Without barriers the frame keeps
    // rendering straight into the view, exactly as before.
    // Only barriers that run an effect need the scene target; paint-order
    // splits (kind None) draw straight to the frame like any segment.
    auto runs_effect = [](const std::vector<BlurOp>& ops) {
        return std::any_of(ops.begin(), ops.end(),
                           [](const BlurOp& op) { return op.kind != EffectKind::None; });
    };
    bool has_blur = runs_effect(m_base_blurs);
    for (const Layer& layer : m_layers) has_blur = has_blur || runs_effect(layer.blurs);

    wgpu::TextureView target = view;
    wgpu::BindGroup globals_bg;
    if (has_blur || m_partial) {
        if (m_partial) {
            // The blit composite consumes one effect-param slot per frame.
            m_effect_param_slots = 0;
            if (m_effect_params_capacity < 256) {
                wgpu::BufferDescriptor pdesc{};
                pdesc.label = "bamboo effect params";
                pdesc.size = 512;
                pdesc.usage = buffer_usage(wgpu::BufferUsage::Uniform,
                                           wgpu::BufferUsage::CopyDst);
                m_effect_params = m_device.CreateBuffer(&pdesc);
                m_effect_params_capacity = pdesc.size;
            }
        }
        wgpu::BindGroupEntry globals_entry{};
        globals_entry.binding = 0;
        globals_entry.buffer = m_uniform;
        globals_entry.size = 16;
        wgpu::BindGroupDescriptor globals_desc{};
        globals_desc.layout = m_tri_layout;
        globals_desc.entryCount = 1;
        globals_desc.entries = &globals_entry;
        globals_bg = m_device.CreateBindGroup(&globals_desc);
    }
    if (m_partial) {
        target = m_retained_view;
    } else if (has_blur) {
        const uint32_t phys_w = uint32_t(std::lround(frame.viewport().w * scale));
        const uint32_t phys_h = uint32_t(std::lround(frame.viewport().h * scale));
        if (!ensure_scene(std::max(phys_w, 1u), std::max(phys_h, 1u))) return;
        target = m_scene_view;
        m_effect_param_slots = 0;
        for (BlurTarget& scratch : m_blur_targets) scratch.in_use = false;

        // Uniform slots per barrier: pyramid passes (downs + ups), the
        // separable pair or the box chain, plus composite and the final blit.
        // Growing here happens before any write this frame.
        size_t barriers = m_base_blurs.size();
        for (const Layer& layer : m_layers) barriers += layer.blurs.size();
        const uint64_t needed = (barriers * 16 + 1) * 256;
        if (needed > m_effect_params_capacity) {
            wgpu::BufferDescriptor desc{};
            desc.label = "bamboo effect params";
            desc.size = needed * 2;
            desc.usage = buffer_usage(wgpu::BufferUsage::Uniform, wgpu::BufferUsage::CopyDst);
            m_effect_params = m_device.CreateBuffer(&desc);
            m_effect_params_capacity = desc.size;
        }

    }

    // Draws the slice of a group between two blur barriers. Batching by
    // pipeline stays inside the slice; the barrier offsets keep the
    // backdrop/content order exact across a blur.
    auto draw_segment = [&](wgpu::RenderPassEncoder& pass, const Group& group,
                            const std::vector<const ImageCache::Frame*>& raster_images,
                            const BlurOp* from, const BlurOp* to) {
        const size_t r0 = group.rect_offset + (from ? from->rects : 0);
        const size_t r1 = group.rect_offset + (to ? to->rects : group.rect_count);
        const size_t g0 = group.glyph_offset + (from ? from->glyphs : 0);
        const size_t g1 = group.glyph_offset + (to ? to->glyphs : group.glyph_count);
        const size_t i0 = group.icon_offset + (from ? from->images : 0);
        const size_t i1 = group.icon_offset + (to ? to->images : group.icon_count);
        const size_t t0 = group.tri_offset + (from ? from->tris : 0);
        const size_t t1 = group.tri_offset + (to ? to->tris : group.tri_count);

        if (r1 > r0) {
            pass.SetBindGroup(0, rect_bg);
            for (const RectRun& run : group.runs) {
                const size_t begin = std::max(run.offset, r0);
                const size_t end = std::min(run.offset + run.count, r1);
                if (end <= begin) continue;
                pass.SetPipeline(run.opaque ? m_rect_opaque_pipeline : m_rect_pipeline);
                ++bench::counters().draw_calls;
                pass.Draw(6, uint32_t(end - begin), 0, uint32_t(begin));
            }
        }
        if (t1 > t0) {
            pass.SetPipeline(m_tri_pipeline);
            pass.SetBindGroup(0, tri_bg);
            pass.SetVertexBuffer(0, m_tri_buffer, t0 * 9 * sizeof(float));
            ++bench::counters().draw_calls;
            pass.Draw(uint32_t(t1 - t0), 1, 0, 0);
        }
        if (g1 > g0) {
            pass.SetPipeline(m_text_pipeline);
            pass.SetBindGroup(0, text_bg);
            ++bench::counters().draw_calls;
            pass.Draw(6, uint32_t(g1 - g0), 0, uint32_t(g0));
        }
        if (i1 > i0) {
            pass.SetPipeline(m_image_pipeline);
            pass.SetBindGroup(0, image_bg);
            ++bench::counters().draw_calls;
            pass.Draw(6, uint32_t(i1 - i0), 0, uint32_t(i0));
        }
        const size_t s0 = from ? from->rasters : 0;
        const size_t s1 = to ? to->rasters : group.raster_count;
        for (size_t i = s0; i < s1; ++i) {
            pass.SetPipeline(m_image_pipeline);
            pass.SetBindGroup(0, raster_bind_group(*raster_images[i]));
            ++bench::counters().draw_calls;
            pass.Draw(6, 1, 0, uint32_t(group.raster_offset + i));
        }
    };


    bool cleared = false;
    auto run_group = [&](const Group& group,
                         const std::vector<const ImageCache::Frame*>& raster_images) {
        size_t barrier = 0;
        for (;;) {
            const BlurOp* from = barrier > 0 ? &group.blurs[barrier - 1] : nullptr;
            const BlurOp* to = barrier < group.blurs.size() ? &group.blurs[barrier] : nullptr;
            bool has_draw = false;
            {
                const size_t r0 = from ? from->rects : 0;
                const size_t r1 = to ? to->rects : group.rect_count;
                const size_t g0 = from ? from->glyphs : 0;
                const size_t g1 = to ? to->glyphs : group.glyph_count;
                const size_t i0 = from ? from->images : 0;
                const size_t i1 = to ? to->images : group.icon_count;
                const size_t s0 = from ? from->rasters : 0;
                const size_t s1 = to ? to->rasters : group.raster_count;
                const size_t t0 = from ? from->tris : 0;
                const size_t t1 = to ? to->tris : group.tri_count;
                has_draw = r1 > r0 || g1 > g0 || i1 > i0 || s1 > s0 || t1 > t0;
            }
            // The very first pass always runs (even empty) to clear the target
            // before a blur can read it.
            if (has_draw || !cleared) {
                auto one_pass = [&](const Rect* scissor_rect) {
                    wgpu::RenderPassColorAttachment color{};
                    color.view = target;
                    color.loadOp = (!cleared && (!m_partial || m_damage_full))
                                           ? wgpu::LoadOp::Clear
                                           : wgpu::LoadOp::Load;
                    color.storeOp = wgpu::StoreOp::Store;
                    color.clearValue = {float(theme.bg.r) / 255.0f, float(theme.bg.g) / 255.0f,
                                        float(theme.bg.b) / 255.0f, float(theme.bg.a) / 255.0f};
                    wgpu::RenderPassDescriptor pass_desc{};
                    pass_desc.colorAttachmentCount = 1;
                    pass_desc.colorAttachments = &color;
                    wgpu::RenderPassEncoder pass = encoder.BeginRenderPass(&pass_desc);
                    if (scissor_rect) {
                        const uint32_t sx = uint32_t(std::max(
                            0.0f, std::floor(scissor_rect->x * scale)));
                        const uint32_t sy = uint32_t(std::max(
                            0.0f, std::floor(scissor_rect->y * scale)));
                        const uint32_t ex = std::min(
                            m_retained_w,
                            uint32_t(std::ceil((scissor_rect->x + scissor_rect->w) * scale)));
                        const uint32_t ey = std::min(
                            m_retained_h,
                            uint32_t(std::ceil((scissor_rect->y + scissor_rect->h) * scale)));
                        if (ex > sx && ey > sy) {
                            pass.SetScissorRect(sx, sy, ex - sx, ey - sy);
                        } else {
                            // Degenerate or fully off-viewport damage rect:
                            // skip the pass entirely. Drawing unscissored
                            // would paint emitted container backgrounds (incl.
                            // the full-window root rect) over retained content
                            // that this frame does not repaint.
                            pass.End();
                            return;
                        }
                    }
                    draw_segment(pass, group, raster_images, from, to);
                    pass.End();
                };
                if (m_partial && !m_damage_full && !m_damage.empty()) {
                    // Scissor per damage rect, never the union: a container
                    // background emitted because it intersects one rect must
                    // not paint over undamaged content between rects.
                    for (const Rect& d : m_damage) one_pass(&d);
                } else {
                    one_pass(nullptr);
                }
                cleared = true;
            }
            if (!to) break;
            execute_effect_op(*to, encoder, globals_bg, scale);
            ++barrier;
        }
    };

    run_group(groups[0], *group_raster_images[0]);
    // Every index layer is a pass over the finished lower layers, in order.
    for (size_t g = 1; g < groups.size(); ++g) {
        if (groups[g].empty()) continue;
        run_group(groups[g], *group_raster_images[g]);
    }

    // Blit source: the scene after blur, or the retained frame after a
    // partial redraw. Surface textures carry no CopyDst usage, so the
    // transfer is a fullscreen composite draw (Rune's blit fallback),
    // not a texture copy - a copy here invalidates the command buffer.
    const wgpu::TextureView* blit_source = nullptr;
    wgpu::LoadOp blit_load = wgpu::LoadOp::Clear;
    if (has_blur) {
        blit_source = &m_scene_view;
    } else if (m_partial) {
        blit_source = &m_retained_view;
        blit_load = wgpu::LoadOp::Load;
    }
    if (blit_source) {
        // The source holds the whole frame: blit it onto the real target.
        const uint32_t slot = effect_param_slot();
        const float values[20] = {
            0.0f, 0.0f, frame.viewport().w, frame.viewport().h,
            0.0f, 0.0f, 0.0f, 0.0f,
            0.0f, 0.0f, 1.0f, 1.0f,
            0.0f, 0.0f, 0.0f, 0.0f,
            0.0f, 0.0f, 0.0f, 0.0f,
        };
        m_queue.WriteBuffer(m_effect_params, slot, values, sizeof(values));

        wgpu::BindGroupEntry entries[3]{};
        entries[0].binding = 0;
        entries[0].buffer = m_effect_params;
        entries[0].offset = slot;
        entries[0].size = 80;
        entries[1].binding = 1;
        entries[1].textureView = *blit_source;
        entries[2].binding = 2;
        entries[2].sampler = m_effect_sampler;
        wgpu::BindGroupDescriptor bg_desc{};
        bg_desc.layout = m_composite_layout;
        bg_desc.entryCount = 3;
        bg_desc.entries = entries;
        const wgpu::BindGroup bg = m_device.CreateBindGroup(&bg_desc);

        wgpu::RenderPassColorAttachment color{};
        color.view = view;
        color.loadOp = blit_load;
        color.storeOp = wgpu::StoreOp::Store;
        color.clearValue = {0.0f, 0.0f, 0.0f, 0.0f};
        wgpu::RenderPassDescriptor pass_desc{};
        pass_desc.colorAttachmentCount = 1;
        pass_desc.colorAttachments = &color;
        wgpu::RenderPassEncoder pass = encoder.BeginRenderPass(&pass_desc);
        pass.SetPipeline(m_blit_pipeline);
        pass.SetBindGroup(0, globals_bg);
        pass.SetBindGroup(1, bg);
        pass.Draw(6);
        pass.End();
    }

    wgpu::CommandBuffer commands = encoder.Finish();
    m_prev_snapshot = std::move(cur_snapshot);
    m_prev_arena = std::move(cur_arena);
    m_prev_global_hash = global_hash;
    m_prev_had_blur = has_blur;
    m_retained_valid = m_partial;
    m_queue.Submit(1, &commands);

}
} // namespace bamboo::render
