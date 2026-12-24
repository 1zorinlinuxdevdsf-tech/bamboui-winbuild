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

// BamboUI · custom GPU surface compositor.
// Samples an offscreen shader/canvas/3D target with rounded corners, clip
// rect, projected 2D/3D transform quads and optional clip-path SDF masking.

struct Globals {
    resolution: vec2<f32>,
    _pad: vec2<f32>,
};

@group(0) @binding(0) var<uniform> globals: Globals;

struct SurfaceInstance {
    rect: vec4<f32>,
    uv: vec4<f32>,
    tint: vec4<f32>,
    clip: vec4<f32>,
    radius: vec4<f32>,
    quad0: vec4<f32>,
    quad1: vec4<f32>,
    quadw: vec4<f32>,
    xform: vec4<f32>,
    cp_box: vec4<f32>,
    cp_a: vec4<f32>,
    cp_b: vec4<f32>,
    cp_c: vec4<f32>,
    cp_p0: vec4<f32>,
    cp_p1: vec4<f32>,
    cp_p2: vec4<f32>,
};

@group(0) @binding(1) var<storage, read> surfaces: array<SurfaceInstance>;
@group(0) @binding(2) var surface_tex: texture_2d<f32>;
@group(0) @binding(3) var surface_sampler: sampler;

struct VSOut {
    @builtin(position) position: vec4<f32>,
    @location(0) world: vec2<f32>,
    @location(1) uv: vec2<f32>,
    @location(2) local: vec2<f32>,
    @location(3) @interpolate(flat) rect: vec4<f32>,
    @location(4) @interpolate(flat) tint: vec4<f32>,
    @location(5) @interpolate(flat) radius: vec4<f32>,
    @location(6) @interpolate(flat) clipv: vec4<f32>,
    @location(7) @interpolate(flat) info_v: vec4<f32>, // iid, flags (1 xform, 2 clip-path), 0, 0
};

const QUAD: array<vec2<f32>, 6> = array<vec2<f32>, 6>(
    vec2<f32>(0.0, 0.0), vec2<f32>(1.0, 0.0), vec2<f32>(0.0, 1.0),
    vec2<f32>(1.0, 0.0), vec2<f32>(1.0, 1.0), vec2<f32>(0.0, 1.0));

@vertex
fn vs_main(@builtin(vertex_index) vid: u32,
           @builtin(instance_index) iid: u32) -> VSOut {
    let inst = surfaces[iid];
    let q = QUAD[vid];
    let clip_flag = select(0.0, 2.0, inst.cp_a.x > 0.5);
    let premult_flag = select(0.0, 4.0, inst.xform.y > 0.5);
    let extra_flags = clip_flag + premult_flag;

    if (inst.xform.x > 0.5) {
        var corner = vec4<f32>(inst.quad0.x, inst.quad0.y, inst.quadw.x, 1.0);
        if (q.x > 0.5 && q.y < 0.5) {
            corner = vec4<f32>(inst.quad0.z, inst.quad0.w, inst.quadw.y, 1.0);
        } else if (q.x > 0.5 && q.y > 0.5) {
            corner = vec4<f32>(inst.quad1.x, inst.quad1.y, inst.quadw.z, 1.0);
        } else if (q.x < 0.5 && q.y > 0.5) {
            corner = vec4<f32>(inst.quad1.z, inst.quad1.w, inst.quadw.w, 1.0);
        }
        let w = max(corner.z, 0.0001);
        let ndc = vec2<f32>((corner.x / globals.resolution.x) * 2.0 - 1.0,
                            1.0 - (corner.y / globals.resolution.y) * 2.0);
        var out: VSOut;
        out.position = vec4<f32>(ndc.x * w, ndc.y * w, 0.0, w);
        out.world = corner.xy;
        out.uv = mix(inst.uv.xy, inst.uv.zw, q);
        out.local = vec2<f32>(inst.rect.x + q.x * inst.rect.z,
                              inst.rect.y + q.y * inst.rect.w);
        out.rect = inst.rect;
        out.tint = inst.tint;
        out.radius = inst.radius;
        out.clipv = inst.clip;
        out.info_v = vec4<f32>(f32(iid), 1.0 + extra_flags, 0.0, 0.0);
        return out;
    }

    var origin = vec2<f32>(inst.rect.x, inst.rect.y);
    var size = vec2<f32>(inst.rect.z, inst.rect.w);
    var uv0 = inst.uv.xy;
    var uv1 = inst.uv.zw;

    if (inst.clip.z > 0.0 && inst.clip.w > 0.0) {
        let lo = max(origin, vec2<f32>(inst.clip.x, inst.clip.y));
        let hi = min(origin + size,
                     vec2<f32>(inst.clip.x + inst.clip.z, inst.clip.y + inst.clip.w));
        if (hi.x <= lo.x || hi.y <= lo.y) {
            var culled: VSOut;
            culled.position = vec4<f32>(2.0, 2.0, 2.0, 1.0);
            culled.world = vec2<f32>(0.0);
            culled.uv = inst.uv.xy;
            culled.local = vec2<f32>(0.0);
            culled.rect = inst.rect;
            culled.tint = inst.tint;
            culled.radius = inst.radius;
            culled.clipv = inst.clip;
            culled.info_v = vec4<f32>(f32(iid), extra_flags, 0.0, 0.0);
            return culled;
        }
        let inv = vec2<f32>(1.0) /
                  max(vec2<f32>(inst.rect.z, inst.rect.w), vec2<f32>(0.000001, 0.000001));
        uv0 = mix(inst.uv.xy, inst.uv.zw, (lo - origin) * inv);
        uv1 = mix(inst.uv.xy, inst.uv.zw, (hi - origin) * inv);
        origin = lo;
        size = hi - lo;
    }

    let p = origin + q * size;
    var out: VSOut;
    out.position = vec4<f32>(
        (p.x / globals.resolution.x) * 2.0 - 1.0,
        1.0 - (p.y / globals.resolution.y) * 2.0,
        0.0, 1.0);
    out.world = p;
    out.uv = mix(uv0, uv1, q);
    out.local = p;
    out.rect = inst.rect;
    out.tint = inst.tint;
    out.radius = inst.radius;
    out.clipv = inst.clip;
    out.info_v = vec4<f32>(f32(iid), clip_flag, 0.0, 0.0);
    return out;
}

fn sd_rounded_box(p: vec2<f32>, half: vec2<f32>, r: vec4<f32>) -> f32 {
    let radius = select(select(r.x, r.w, p.y > 0.0),
                        select(r.y, r.z, p.y > 0.0),
                        p.x > 0.0);
    let rr = min(radius, min(half.x, half.y));
    let q = abs(p) - half + vec2<f32>(rr, rr);
    return length(max(q, vec2<f32>(0.0))) + min(max(q.x, q.y), 0.0) - rr;
}

fn poly_point(inst: SurfaceInstance, idx: i32) -> vec2<f32> {
    if (idx == 0) { return inst.cp_p0.xy; }
    if (idx == 1) { return inst.cp_p0.zw; }
    if (idx == 2) { return inst.cp_p1.xy; }
    if (idx == 3) { return inst.cp_p1.zw; }
    if (idx == 4) { return inst.cp_p2.xy; }
    return inst.cp_p2.zw;
}

fn clip_path_coverage(inst: SurfaceInstance, lw: vec2<f32>, aa: f32) -> f32 {
    let kind = inst.cp_a.x;
    if (kind < 0.5) { return 1.0; }
    let q = lw - inst.cp_box.xy;
    let sz = inst.cp_box.zw;
    if (kind < 1.5) {
        let dx = min(q.x - inst.cp_b.y, sz.x - inst.cp_b.w - q.x);
        let dy = min(q.y - inst.cp_b.z, sz.y - inst.cp_c.x - q.y);
        return smoothstep(-aa, aa, min(dx, dy));
    }
    if (kind < 2.5) {
        let c = vec2<f32>(inst.cp_a.y, inst.cp_a.z);
        return smoothstep(-aa, aa, max(inst.cp_a.w, 0.001) - length(q - c));
    }
    if (kind < 3.5) {
        let c = vec2<f32>(inst.cp_a.y, inst.cp_a.z);
        let rr = max(vec2<f32>(inst.cp_a.w, inst.cp_b.x), vec2<f32>(0.001, 0.001));
        let v = (q - c) / rr;
        let edge = aa / max(min(rr.x, rr.y), 0.001);
        return 1.0 - smoothstep(1.0 - edge, 1.0 + edge, length(v));
    }
    if (kind < 4.5) {
        let count = i32(inst.cp_c.y);
        var inside = false;
        for (var i = 0; i < 6; i = i + 1) {
            if (i >= count) { break; }
            let j = select(i - 1, count - 1, i == 0);
            let pi = poly_point(inst, i);
            let pj = poly_point(inst, j);
            if (((pi.y > q.y) != (pj.y > q.y)) &&
                (q.x < (pj.x - pi.x) * (q.y - pi.y) /
                           select(pj.y - pi.y, 1.0, pj.y == pi.y) + pi.x)) {
                inside = !inside;
            }
        }
        return select(0.0, 1.0, inside);
    }
    return 1.0;
}

@fragment
fn fs_main(in: VSOut) -> @location(0) vec4<f32> {
    let iid = u32(in.info_v.x + 0.5);
    let flags = u32(in.info_v.y + 0.5);
    let aa = max(fwidth(in.local.x) * 0.5, 0.25);

    if ((flags & 1u) != 0u && in.clipv.z > 0.0 && in.clipv.w > 0.0) {
        if (in.world.x < in.clipv.x || in.world.x > in.clipv.x + in.clipv.z ||
            in.world.y < in.clipv.y || in.world.y > in.clipv.y + in.clipv.w) {
            discard;
        }
    }

    let texel = textureSample(surface_tex, surface_sampler, in.uv);
    var edge = 1.0;
    if (max(max(in.radius.x, in.radius.y), max(in.radius.z, in.radius.w)) > 0.0) {
        let half = vec2<f32>(in.rect.z, in.rect.w) * 0.5;
        let local = in.local - vec2<f32>(in.rect.x, in.rect.y) - half;
        let d = sd_rounded_box(local, half, in.radius);
        edge = 1.0 - smoothstep(-aa, aa, d);
    }
    var cp = 1.0;
    if ((flags & 2u) != 0u) {
        cp = clip_path_coverage(surfaces[iid], in.local, aa);
    }
    let mask = in.tint.a * edge * cp;
    let a = texel.a * mask;
    if ((flags & 4u) != 0u) {
        // Premultiplied target (React Bits shaders): RGB already carries its
        // coverage, so do not multiply it by alpha a second time.
        return vec4<f32>(texel.rgb * in.tint.rgb * mask, a);
    }
    return vec4<f32>(texel.rgb * in.tint.rgb * a, a);
}
