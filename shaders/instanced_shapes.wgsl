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

// BamboUI · instanced analytic-AA shapes.
// One 6-vertex quad per instance; each fragment evaluates an exact/analytic
// signed-distance function and derives a fractional coverage from fwidth()
// of the distance (physical pixel footprint, so DPR scaling is automatic when
// logical coordinates are used with a scaled viewport). Premultiplied output.
//
// Shared by the public bamboo::gpu::InstancedShapes API and the renderer's
// Canvas2D batch (shaders/instanced_shapes.wgsl + include/bamboo/gpu/InstancedShapes.hpp).

struct Globals {
    resolution: vec2<f32>,
    _pad: vec2<f32>,
};

@group(0) @binding(0) var<uniform> globals: Globals;

struct AaInstance {
    rect: vec4<f32>,      // padded world AABB x,y,w,h
    color0: vec4<f32>,    // straight RGBA
    color1: vec4<f32>,    // straight RGBA gradient end
    params: vec4<f32>,    // kind, border_width, corner_radius, aa_width
    xform: vec4<f32>,     // center.x, center.y, cos(rot), sin(rot)
    shape: vec4<f32>,     // half.x, half.y, thickness, polygon count
    arc: vec4<f32>,       // arc start, sweep, 0, 0
    p0: vec4<f32>,        // capsule a.xy, b.xy
    p1: vec4<f32>,        // gradient origin.xy, axis.xy (linear) / radius (radial)
    poly: array<vec4<f32>, 4>, // up to 8 polygon points (world xy pairs)
    extras: vec4<f32>,    // softness, gradient_mode (0 solid/1 linear/2 radial), 0, flags
    clip: vec4<f32>,      // clip rect x,y,w,h (w<=0 none)
};

@group(0) @binding(1) var<storage, read> instances: array<AaInstance>;

struct VSOut {
    @builtin(position) position: vec4<f32>,
    @location(0) world: vec2<f32>,
    @location(1) @interpolate(flat) iid: u32,
};

const QUAD: array<vec2<f32>, 6> = array<vec2<f32>, 6>(
    vec2<f32>(0.0, 0.0), vec2<f32>(1.0, 0.0), vec2<f32>(0.0, 1.0),
    vec2<f32>(1.0, 0.0), vec2<f32>(1.0, 1.0), vec2<f32>(0.0, 1.0));

@vertex
fn vs_main(@builtin(vertex_index) vid: u32,
           @builtin(instance_index) iid: u32) -> VSOut {
    let inst = instances[iid];
    let q = QUAD[vid];
    var out: VSOut;
    let p = inst.rect.xy + q * inst.rect.zw;
    out.position = vec4<f32>(
        (p.x / max(globals.resolution.x, 1.0)) * 2.0 - 1.0,
        1.0 - (p.y / max(globals.resolution.y, 1.0)) * 2.0,
        0.0, 1.0);
    out.world = p;
    out.iid = iid;
    return out;
}

fn rotate_local(p: vec2<f32>, center: vec2<f32>, c: f32, s: f32) -> vec2<f32> {
    let d = p - center;
    return vec2<f32>(c * d.x + s * d.y, -s * d.x + c * d.y);
}

fn sd_round_box(p: vec2<f32>, half: vec2<f32>, radius: f32) -> f32 {
    let rr = min(max(radius, 0.0), min(half.x, half.y));
    let q = abs(p) - half + vec2<f32>(rr, rr);
    return length(max(q, vec2<f32>(0.0))) + min(max(q.x, q.y), 0.0) - rr;
}

fn sd_ellipse_approx(p: vec2<f32>, radii: vec2<f32>) -> f32 {
    let r = max(radii, vec2<f32>(0.0001, 0.0001));
    let l = length(p / r);
    return (l - 1.0) * min(r.x, r.y);
}

fn sd_segment(p: vec2<f32>, a: vec2<f32>, b: vec2<f32>) -> f32 {
    let pa = p - a;
    let ba = b - a;
    let h = clamp(dot(pa, ba) / max(dot(ba, ba), 0.000001), 0.0, 1.0);
    return length(pa - ba * h);
}

fn sd_arc(p: vec2<f32>, radii: vec2<f32>, thickness: f32, start: f32, sweep: f32) -> f32 {
    let r = max(radii, vec2<f32>(0.0001, 0.0001));
    let radial = (length(p / r) - 1.0) * min(r.x, r.y);
    if (abs(sweep) >= 6.2831853) {
        return abs(radial) - thickness * 0.5;
    }
    let ang = atan2(p.y / r.y, p.x / r.x);
    let mid = start + sweep * 0.5;
    let rel = atan2(sin(ang - mid), cos(ang - mid));
    if (abs(rel) <= abs(sweep) * 0.5) {
        return abs(radial) - thickness * 0.5;
    }
    let e0 = vec2<f32>(cos(start) * r.x, sin(start) * r.y);
    let e1 = vec2<f32>(cos(start + sweep) * r.x, sin(start + sweep) * r.y);
    let d0 = length(p - e0) - thickness * 0.5;
    let d1 = length(p - e1) - thickness * 0.5;
    return min(d0, d1);
}

fn poly_point(inst: AaInstance, index: i32) -> vec2<f32> {
    let pair = index / 2;
    let v = inst.poly[pair];
    return select(v.xy, v.zw, (index & 1) != 0);
}

fn sd_polygon(p: vec2<f32>, inst: AaInstance, count: i32) -> f32 {
    var d = dot(p - poly_point(inst, 0), p - poly_point(inst, 0));
    var s = 1.0;
    for (var i = 0; i < 8; i = i + 1) {
        if (i >= count) { break; }
        let j = select(i - 1, count - 1, i == 0);
        let vi = poly_point(inst, i);
        let vj = poly_point(inst, j);
        let e = vj - vi;
        let w = p - vi;
        let b = w - e * clamp(dot(w, e) / max(dot(e, e), 0.000001), 0.0, 1.0);
        d = min(d, dot(b, b));
        let c1 = p.y >= vi.y;
        let c2 = p.y < vj.y;
        let c3 = e.x * w.y > e.y * w.x;
        if ((c1 && c2 && c3) || (!c1 && !c2 && !c3)) {
            s = -s;
        }
    }
    return s * sqrt(max(d, 0.0));
}

fn gradient_t(inst: AaInstance, p: vec2<f32>) -> f32 {
    let mode = inst.extras.y;
    if (mode > 1.5) {
        return clamp(length(p - inst.p1.xy) / max(inst.p1.z, 0.0001), 0.0, 1.0);
    }
    if (mode > 0.5) {
        let t = dot(p - inst.p1.xy, inst.p1.zw) + 0.5;
        return clamp(t, 0.0, 1.0);
    }
    return 0.0;
}

fn coverage_from(d: f32, fw: f32, aa_width: f32, softness: f32) -> f32 {
    let ramp = max(fw * max(aa_width, 0.05), 0.00001) + 2.0 * max(softness, 0.0);
    return clamp(0.5 - d / ramp, 0.0, 1.0);
}

@fragment
fn fs_main(in: VSOut) -> @location(0) vec4<f32> {
    let inst = instances[in.iid];
    let p = in.world;
    if (inst.clip.z > 0.0 && inst.clip.w > 0.0) {
        if (p.x < inst.clip.x || p.x > inst.clip.x + inst.clip.z ||
            p.y < inst.clip.y || p.y > inst.clip.y + inst.clip.w) {
            discard;
        }
    }
    let kind = inst.params.x;
    var d = 0.0;
    if (kind < 0.5) {
        let q = rotate_local(p, inst.xform.xy, inst.xform.z, inst.xform.w);
        d = sd_round_box(q, inst.shape.xy, inst.params.z);
    } else if (kind < 1.5) {
        let q = rotate_local(p, inst.xform.xy, inst.xform.z, inst.xform.w);
        d = sd_ellipse_approx(q, inst.shape.xy);
    } else if (kind < 2.5) {
        d = sd_segment(p, inst.p0.xy, inst.p0.zw) - inst.shape.z * 0.5;
    } else if (kind < 3.5) {
        let q = rotate_local(p, inst.xform.xy, inst.xform.z, inst.xform.w);
        d = sd_arc(q, inst.shape.xy, inst.shape.z, inst.arc.x, inst.arc.y);
    } else {
        d = sd_polygon(p, inst, i32(inst.shape.w));
    }

    let fw = max(fwidth(d), 0.00001);
    let aa_width = inst.params.w;
    let softness = inst.extras.x;
    var cov = coverage_from(d, fw, aa_width, softness);
    let border = max(inst.params.y, 0.0);
    let stroke_only = (u32(inst.extras.w) & 1u) != 0u;
    if (border > 0.0 && (kind < 1.5) && stroke_only) {
        let inner = coverage_from(d + border, fw, aa_width, softness);
        cov = clamp(cov - inner, 0.0, 1.0);
    }

    var color = inst.color0;
    if (inst.extras.y > 0.5) {
        color = mix(inst.color0, inst.color1, gradient_t(inst, p));
    }
    let alpha = clamp(color.a * cov, 0.0, 1.0);
    return vec4<f32>(color.rgb * alpha, alpha);
}
