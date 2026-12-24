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

// BamboUI · rounded-rect pipeline
// One instanced draw for every rect: fill, per-corner radius, border,
// analytic shadow, analytic anti-aliasing and a per-instance clip rect.
// No MSAA, no blur passes.
//
// The same instance can describe a line at any angle, a regular polygon or an
// ellipse: shape.x picks the signed-distance function, so those cost exactly
// what a rounded rect costs.

struct Globals {
    resolution: vec2<f32>,
    _pad: vec2<f32>,
};

@group(0) @binding(0) var<uniform> globals: Globals;

struct Instance {
    rect: vec4<f32>,          // x, y, w, h (logical px)
    color: vec4<f32>,         // premultiplied
    border_color: vec4<f32>,  // premultiplied
    radius: vec4<f32>,        // tl, tr, br, bl
    params: vec4<f32>,        // border_width, superellipse, gradient, p1;
                              // shadow kind: geometry clip x, y, w, h (w = 0 none)
    shadow: vec4<f32>,        // blur, spread, spread_x, spread_y
    shadow2: vec4<f32>,       // dx, dy, intensity, opacity
    shadow_color: vec4<f32>,  // premultiplied
    clip: vec4<f32>,          // x, y, w, h; w/h <= 0 means no clip
    shape: vec4<f32>,         // kind (0 rect, 1 line, 2 polygon, 3 ellipse,
                              // 4 shadow, 5 underline), half line width,
                              // angle (rad), polygon sides / underline pattern
    grad_from: vec4<f32>,     // premultiplied gradient start
    grad_to: vec4<f32>,       // premultiplied gradient end
    grad_axis: vec4<f32>,     // xy fill axis, zw border-gradient axis
    xform: vec4<f32>,         // x: 1 = projected quad corners are valid
    quad0: vec4<f32>,         // tl.xy, tr.xy
    quad1: vec4<f32>,         // br.xy, bl.xy
    quadw: vec4<f32>,         // homogeneous w at tl, tr, br, bl
    cp_box: vec4<f32>,        // clip-path node box x,y,w,h
    cp_a: vec4<f32>,          // kind (0 none,1 inset,2 circle,3 ellipse,4 polygon), cx, cy, rx
    cp_b: vec4<f32>,          // ry, inset_l, inset_t, inset_r
    cp_c: vec4<f32>,          // inset_b, point_count, 0, 0
    cp_p0: vec4<f32>,         // polygon points 0,1 (box-local px)
    cp_p1: vec4<f32>,         // polygon points 2,3
    cp_p2: vec4<f32>,         // polygon points 4,5
    grad_mid0: vec4<f32>,     // extra stop 1 premultiplied
    grad_mid1: vec4<f32>,     // extra stop 2 premultiplied
    grad_pos: vec4<f32>,      // stop positions 0..1 (first four)
    grad_info: vec4<f32>,     // x: radial flag, y: stop count, z/w reserved
};

@group(0) @binding(1) var<storage, read> instances: array<Instance>;

// Everything the fragment shader needs rides in flat varyings: the provoking
// vertex hands the instance fields over once, so a fragment never reloads the
// storage buffer. `world` is the only interpolated value.
struct VSOut {
    @builtin(position) position: vec4<f32>,
    @location(0) world: vec2<f32>,
    @location(1) @interpolate(flat) rect: vec4<f32>,
    @location(2) @interpolate(flat) color: vec4<f32>,
    @location(3) @interpolate(flat) border_color: vec4<f32>,
    @location(4) @interpolate(flat) radius: vec4<f32>,
    @location(5) @interpolate(flat) params: vec4<f32>,
    @location(6) @interpolate(flat) shadow: vec4<f32>,
    @location(7) @interpolate(flat) shadow2: vec4<f32>,
    @location(8) @interpolate(flat) shadow_color: vec4<f32>,
    @location(9) @interpolate(flat) shapev: vec4<f32>,
    // 1 for a plain opaque rectangle: no SDF, no AA fringe, no blending.
    @location(10) @interpolate(flat) simple: u32,
    @location(11) @interpolate(flat) grad_from: vec4<f32>,
    @location(12) @interpolate(flat) grad_to: vec4<f32>,
    @location(13) @interpolate(flat) grad_axis: vec4<f32>,
    // local.xy = pre-transform local position, z = instance index, w = flags
    // (bit 0 transformed quad, bit 1 clip-path active).
    @location(14) local_iid: vec4<f32>,
    // Packed extended gradient: x/y = mid stop RGBA8, z = 4 positions (8-bit),
    // w = bit0 radial, bits 8.. stop count. Using one vec4<u32> keeps vertex
    // outputs within WebGPU's 16-location limit.
    @location(15) @interpolate(flat) grad_extra: vec4<u32>,
};

const QUAD: array<vec2<f32>, 6> = array<vec2<f32>, 6>(
    vec2<f32>(0.0, 0.0), vec2<f32>(1.0, 0.0), vec2<f32>(0.0, 1.0),
    vec2<f32>(1.0, 0.0), vec2<f32>(1.0, 1.0), vec2<f32>(0.0, 1.0),
);

// A plain opaque rectangle needs no antialiasing: its edges are axis aligned
// and its quad can be exactly its box. That is the case the fragment shader
// answers with the raw colour, and the one the renderer routes to the opaque
// pipeline where the blend unit is switched off.
fn is_simple(inst: Instance) -> bool {
    return inst.shape.x <= 0.5 &&
           inst.params.x <= 0.0 &&
           inst.params.z <= 0.0 &&
           inst.xform.x <= 0.5 &&
           inst.cp_a.x <= 0.5 &&
           inst.color.a >= 0.999 &&
           max(max(inst.radius.x, inst.radius.y),
               max(inst.radius.z, inst.radius.w)) <= 0.0;
}

fn pack_byte(v: f32) -> u32 {
    return u32(clamp(v, 0.0, 1.0) * 255.0 + 0.5);
}

fn pack_rgba8(c: vec4<f32>) -> u32 {
    return pack_byte(c.r) | (pack_byte(c.g) << 8u) |
           (pack_byte(c.b) << 16u) | (pack_byte(c.a) << 24u);
}

fn pack_grad_extra(inst: Instance) -> vec4<u32> {
    let p = inst.grad_pos;
    let pos = pack_byte(p.x) | (pack_byte(p.y) << 8u) |
              (pack_byte(p.z) << 16u) | (pack_byte(p.w) << 24u);
    let info = select(0u, 1u, inst.grad_info.x > 0.5) |
               (u32(clamp(inst.grad_info.y, 0.0, 10.0) + 0.5) << 8u);
    return vec4<u32>(pack_rgba8(inst.grad_mid0), pack_rgba8(inst.grad_mid1), pos, info);
}

fn fill_flat(base: VSOut, inst: Instance) -> VSOut {
    var out = base;
    out.rect = inst.rect;
    out.color = inst.color;
    out.border_color = inst.border_color;
    out.radius = inst.radius;
    out.params = inst.params;
    out.shadow = inst.shadow;
    out.shadow2 = inst.shadow2;
    out.shadow_color = inst.shadow_color;
    out.shapev = inst.shape;
    out.grad_from = inst.grad_from;
    out.grad_to = inst.grad_to;
    out.grad_axis = inst.grad_axis;
    return out;
}

@vertex
fn vs_main(@builtin(vertex_index) vid: u32,
           @builtin(instance_index) iid: u32) -> VSOut {
    let inst = instances[iid];
    let simple = is_simple(inst);
    let clip_flag = select(0.0, 2.0, inst.cp_a.x > 0.5);

    if (inst.xform.x > 0.5) {
        let q = QUAD[vid];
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
        let local = vec2<f32>(inst.rect.x + q.x * inst.rect.z,
                              inst.rect.y + q.y * inst.rect.w);
        out.local_iid = vec4<f32>(local.x, local.y, f32(iid), 1.0 + clip_flag);
        out.grad_extra = pack_grad_extra(inst);
        out.simple = 0u;
        return fill_flat(out, inst);
    }

    let gx = inst.shadow.y + inst.shadow.z;
    let gy = inst.shadow.y + inst.shadow.w;
    let grow = max(max(gx, gy), 0.0);
    let pad = select(0.0,
                     2.0 + inst.shadow.x + abs(inst.shadow2.x) +
                         abs(inst.shadow2.y) + grow,
                     !simple);
    var origin = vec2<f32>(inst.rect.x - pad, inst.rect.y - pad);
    var size = vec2<f32>(inst.rect.z + pad * 2.0, inst.rect.w + pad * 2.0);

    var lo = origin;
    var hi = origin + size;
    if (inst.clip.z > 0.0 && inst.clip.w > 0.0) {
        lo = max(lo, vec2<f32>(inst.clip.x, inst.clip.y));
        hi = min(hi, vec2<f32>(inst.clip.x + inst.clip.z, inst.clip.y + inst.clip.w));
    }
    if (inst.shape.x > 3.5 && inst.params.z > 0.0 && inst.params.w > 0.0) {
        lo = max(lo, vec2<f32>(inst.params.x, inst.params.y));
        hi = min(hi, vec2<f32>(inst.params.x + inst.params.z,
                               inst.params.y + inst.params.w));
    }
    if (hi.x <= lo.x || hi.y <= lo.y) {
        var culled: VSOut;
        culled.position = vec4<f32>(2.0, 2.0, 2.0, 1.0);
        culled.world = vec2<f32>(0.0);
        culled.local_iid = vec4<f32>(0.0, 0.0, f32(iid), clip_flag);
        culled.grad_extra = pack_grad_extra(inst);
        culled.simple = 0u;
        return fill_flat(culled, inst);
    }
    origin = lo;
    size = hi - lo;

    let p = origin + QUAD[vid] * size;

    var out: VSOut;
    out.position = vec4<f32>(
        (p.x / globals.resolution.x) * 2.0 - 1.0,
        1.0 - (p.y / globals.resolution.y) * 2.0,
        0.0, 1.0);
    out.world = p;
    out.local_iid = vec4<f32>(p.x, p.y, f32(iid), clip_flag);
    out.grad_extra = pack_grad_extra(inst);
    out.simple = select(0u, 1u, simple);
    return fill_flat(out, inst);
}

fn sd_rounded_box(p: vec2<f32>, half: vec2<f32>, r: vec4<f32>) -> f32 {
    return sd_rounded_box_power(p, half, r, 0.0);
}

// The same box with a power-norm instead of length(): |x|^n + |y|^n = rr^n,
// n = power. 4 is Discord's squircle; 0 keeps circular corners.
fn sd_rounded_box_power(p: vec2<f32>, half: vec2<f32>, r: vec4<f32>, power: f32) -> f32 {
    let radius = select(select(r.x, r.w, p.y > 0.0),
                        select(r.y, r.z, p.y > 0.0),
                        p.x > 0.0);
    let rr = min(radius, min(half.x, half.y));
    let q = abs(p) - half + vec2<f32>(rr, rr);
    let inside = min(max(q.x, q.y), 0.0);
    if (power >= 2.0) {
        let m = max(q, vec2<f32>(0.0));
        let d = pow(pow(m.x, power) + pow(m.y, power), 1.0 / power);
        return d + inside - rr;
    }
    return length(max(q, vec2<f32>(0.0))) + inside - rr;
}

fn sd_segment(p: vec2<f32>, a: vec2<f32>, b: vec2<f32>) -> f32 {
    let pa = p - a;
    let ba = b - a;
    let h = clamp(dot(pa, ba) / max(dot(ba, ba), 0.0001), 0.0, 1.0);
    return length(pa - ba * h);
}

// Capsule across the box at any angle. The segment is shortened by half the
// line width so the round caps stay inside the instance quad.
fn sd_line(p: vec2<f32>, half: vec2<f32>, angle: f32, width: f32) -> f32 {
    let dir = vec2<f32>(cos(angle), sin(angle));
    let room = max(half - vec2<f32>(width * 0.5, width * 0.5), vec2<f32>(0.0, 0.0));
    var len = 100000.0;
    if (abs(dir.x) > 0.0001) {
        len = min(len, room.x / abs(dir.x));
    }
    if (abs(dir.y) > 0.0001) {
        len = min(len, room.y / abs(dir.y));
    }
    return sd_segment(p, dir * -len, dir * len) - width * 0.5;
}

// Regular polygon (triangles included) with a circumradius, rotated. The point
// is folded into the sector of its nearest edge, so one segment test is enough.
fn sd_polygon(p: vec2<f32>, radius: f32, sides: f32, rot: f32) -> f32 {
    let step = 6.28318530718 / max(sides, 3.0);
    let a = atan2(p.y, p.x) - rot;
    let sector = floor((a + step * 0.5) / step);
    let centre = sector * step;
    let v0 = vec2<f32>(cos(centre - step * 0.5), sin(centre - step * 0.5)) * radius;
    let v1 = vec2<f32>(cos(centre + step * 0.5), sin(centre + step * 0.5)) * radius;
    let edge = v1 - v0;
    let d = sd_segment(p, v0, v1);
    // The centre is always inside, so its side of the edge defines the sign.
    let side = edge.x * (p.y - v0.y) - edge.y * (p.x - v0.x);
    let middle = edge.x * (0.0 - v0.y) - edge.y * (0.0 - v0.x);
    return select(d, -d, side * middle > 0.0);
}

// A circle is exact; on a non-square box this is the usual elliptical approx.
fn sd_ellipse(p: vec2<f32>, half: vec2<f32>) -> f32 {
    let r = min(half.x, half.y);
    let q = p / max(half, vec2<f32>(0.0001, 0.0001));
    return (length(q) - 1.0) * r;
}

// Diagnostic underlines: one analytic stroke driven by the box width, so a
// span over a 100k-px line still costs a single SDF instance. `style` is the
// public UnderlineStyle (0 wavy, 1 straight, 2 dotted, 3 double).
fn sd_underline(style: f32, p: vec2<f32>, half: vec2<f32>, thickness: f32) -> f32 {
    let t = max(thickness, 0.6);
    // Double: two hairlines one pixel apart.
    if (style > 2.5) {
        let off = max(t * 1.2, 1.0);
        return min(abs(p.y - off), abs(p.y + off)) - t * 0.5;
    }
    // Dotted: exact distance to the nearest dot centre along x.
    if (style > 1.5) {
        let period = max(t * 3.0, 3.0);
        let dx = p.x - round(p.x / period) * period;
        return length(vec2<f32>(dx, p.y)) - max(t * 0.9, 0.7);
    }
    // Straight: a single hairline through the box centre.
    if (style > 0.5) {
        return abs(p.y) - t * 0.5;
    }
    // Wavy: sine with a 4-px period at t = 1, amplitude sized to the box.
    let amp = clamp(half.y - t * 0.6, 0.8, 2.2);
    let wave = sin(p.x * 1.5707963 / max(t, 0.6)) * amp;
    return abs(p.y - wave) - t * 0.5;
}

fn shape_distance(kind: f32, shapev: vec4<f32>, radius: vec4<f32>,
                  p: vec2<f32>, half: vec2<f32>) -> f32 {
    if (kind > 4.5) {
        return sd_underline(shapev.w, p, half, shapev.y);
    }
    if (kind > 2.5) {
        return sd_ellipse(p, half);
    }
    if (kind > 1.5) {
        return sd_polygon(p, min(half.x, half.y), shapev.w, shapev.z);
    }
    if (kind > 0.5) {
        return sd_line(p, half, shapev.z, max(shapev.y * 2.0, 0.5));
    }
    // For a rect, shape.y carries the superellipse exponent (0 = circle).
    return sd_rounded_box_power(p, half, radius, shapev.y);
}

fn unpack_rgba8(u: u32) -> vec4<f32> {
    return vec4<f32>(f32(u & 255u), f32((u >> 8u) & 255u),
                     f32((u >> 16u) & 255u), f32((u >> 24u) & 255u)) / 255.0;
}

fn unpack_pos(u: u32, idx: u32) -> f32 {
    return f32((u >> (idx * 8u)) & 255u) / 255.0;
}

fn gradient_color_v(in: VSOut, lw: vec2<f32>) -> vec4<f32> {
    let gmid0 = unpack_rgba8(in.grad_extra.x);
    let gmid1 = unpack_rgba8(in.grad_extra.y);
    let gpos = in.grad_extra.z;
    let radial = (in.grad_extra.w & 1u) != 0u;
    let count = f32((in.grad_extra.w >> 8u) & 255u);
    let size = max(vec2<f32>(in.rect.z, in.rect.w), vec2<f32>(0.0001, 0.0001));
    let uv = (lw - vec2<f32>(in.rect.x, in.rect.y)) / size;
    var t = 0.0;
    if (radial) {
        let c = in.grad_axis.xy;
        let rr = max(in.grad_axis.zw, vec2<f32>(0.0001, 0.0001));
        t = clamp(length((uv - c) / rr), 0.0, 1.0);
    } else {
        t = clamp(dot(uv - vec2<f32>(0.5), in.grad_axis.xy) + 0.5, 0.0, 1.0);
    }
    let p0 = unpack_pos(gpos, 0u);
    let p1 = unpack_pos(gpos, 1u);
    let p2 = unpack_pos(gpos, 2u);
    let p3 = unpack_pos(gpos, 3u);
    if (count < 2.5) {
        let span = max(p1 - p0, 0.0001);
        return mix(in.grad_from, in.grad_to, clamp((t - p0) / span, 0.0, 1.0));
    } else if (count < 3.5) {
        if (t <= p1) {
            return mix(in.grad_from, gmid0, clamp((t - p0) / max(p1 - p0, 0.0001), 0.0, 1.0));
        }
        return mix(gmid0, in.grad_to, clamp((t - p1) / max(p2 - p1, 0.0001), 0.0, 1.0));
    } else {
        if (t <= p1) {
            return mix(in.grad_from, gmid0, clamp((t - p0) / max(p1 - p0, 0.0001), 0.0, 1.0));
        } else if (t <= p2) {
            return mix(gmid0, gmid1, clamp((t - p1) / max(p2 - p1, 0.0001), 0.0, 1.0));
        }
        return mix(gmid1, in.grad_to, clamp((t - p2) / max(p3 - p2, 0.0001), 0.0, 1.0));
    }
}

fn poly_point_i(iid: u32, idx: i32) -> vec2<f32> {
    if (idx == 0) { return instances[iid].cp_p0.xy; }
    if (idx == 1) { return instances[iid].cp_p0.zw; }
    if (idx == 2) { return instances[iid].cp_p1.xy; }
    if (idx == 3) { return instances[iid].cp_p1.zw; }
    if (idx == 4) { return instances[iid].cp_p2.xy; }
    return instances[iid].cp_p2.zw;
}

fn clip_coverage_v(in: VSOut, lw: vec2<f32>, aa: f32) -> f32 {
    let flags = u32(in.local_iid.w + 0.5);
    if ((flags & 2u) == 0u) { return 1.0; }
    let iid = u32(in.local_iid.z + 0.5);
    let cpa = instances[iid].cp_a;
    let kind = cpa.x;
    if (kind < 0.5) { return 1.0; }
    let q = lw - instances[iid].cp_box.xy;
    let sz = instances[iid].cp_box.zw;
    if (kind < 1.5) {
        let cpb = instances[iid].cp_b;
        let left = cpb.y;
        let top = cpb.z;
        let right = cpb.w;
        let bottom = instances[iid].cp_c.x;
        let dx = min(q.x - left, sz.x - right - q.x);
        let dy = min(q.y - top, sz.y - bottom - q.y);
        return smoothstep(-aa, aa, min(dx, dy));
    }
    if (kind < 2.5) {
        let c = vec2<f32>(cpa.y, cpa.z);
        let rr = max(cpa.w, 0.001);
        return smoothstep(-aa, aa, rr - length(q - c));
    }
    if (kind < 3.5) {
        let c = vec2<f32>(cpa.y, cpa.z);
        let rr = max(vec2<f32>(cpa.w, instances[iid].cp_b.x), vec2<f32>(0.001, 0.001));
        let v = (q - c) / rr;
        let edge = aa / max(min(rr.x, rr.y), 0.001);
        return 1.0 - smoothstep(1.0 - edge, 1.0 + edge, length(v));
    }
    if (kind < 4.5) {
        let count = i32(instances[iid].cp_c.y);
        var inside = false;
        for (var i = 0; i < 6; i = i + 1) {
            if (i >= count) { break; }
            let j = select(i - 1, count - 1, i == 0);
            let pi = poly_point_i(iid, i);
            let pj = poly_point_i(iid, j);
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
    // One physical pixel of transition, in local logical px. Computed before
    // any branch so derivatives stay in uniform control flow.
    let lw = in.local_iid.xy;
    let flags = u32(in.local_iid.w + 0.5);
    let aa = max(fwidth(lw.x) * 0.5, 0.25);
    if ((flags & 1u) != 0u) {
        let cid = u32(in.local_iid.z + 0.5);
        let clipv = instances[cid].clip;
        if (clipv.z > 0.0 && clipv.w > 0.0) {
            if (in.world.x < clipv.x || in.world.x > clipv.x + clipv.z ||
                in.world.y < clipv.y || in.world.y > clipv.y + clipv.w) {
                discard;
            }
        }
    }

    // Plain opaque fill: the quad is exactly the rect, so this is the answer.
    if (in.simple != 0u) {
        return in.color;
    }

    let size = vec2<f32>(in.rect.z, in.rect.w);
    let half = size * 0.5;
    let p = lw - vec2<f32>(in.rect.x, in.rect.y) - half;

    // Interior fast path for rounded rectangles: away from the corners and
    // the border ring the SDF is strictly negative (coverage 1, ring 0).
    // Large panels spend almost every fragment here, so skipping the SDF,
    // the two smoothsteps and the border math matters on integrated GPUs.
    if (in.shapev.x <= 0.5 && in.shapev.y <= 0.5 && (flags & 2u) == 0u) {
        let max_radius = max(max(in.radius.x, in.radius.y),
                             max(in.radius.z, in.radius.w));
        let border = max(in.params.x, 0.0);
        let inset = max_radius + border + aa * 2.0 + 0.5;
        var interior = abs(p.x) <= half.x - inset && abs(p.y) <= half.y - inset;
        // Rounded-full squares are exact circles. Their large radii defeat
        // the box inset above, so test the circle directly with a squared
        // distance (no sqrt/SDF) for the whole opaque disc interior.
        let min_radius = min(min(in.radius.x, in.radius.y),
                             min(in.radius.z, in.radius.w));
        let min_half = min(half.x, half.y);
        if (!interior && abs(half.x - half.y) <= 0.01 &&
            min_radius >= min_half - 0.01) {
            let rr = min_half - (border + aa * 2.0 + 0.5);
            interior = rr > 0.0 && dot(p, p) <= rr * rr;
        }
        if (interior) {
            var fill_color = in.color;
            if (in.params.z > 0.0) {
                fill_color = gradient_color_v(in, lw);
            }
            return fill_color;
        }
    }

    // Kind 4 is a pure shadow instance: coverage only, no fill and no ring.
    // Spread moves the silhouette and its radii together, so the shadow keeps
    // the node's shape; several instances stack far to near.
    if (in.shapev.x > 3.5) {
        // Dispersion per axis: the uniform spread plus the lateral/vertical
        // extras. Radii take the smaller growth so corners stay inside.
        let gx = in.shadow.y + in.shadow.z;
        let gy = in.shadow.y + in.shadow.w;
        let s_half = max(half + vec2<f32>(gx, gy), vec2<f32>(0.0));
        let s_radius = max(in.radius + vec4<f32>(min(gx, gy)), vec4<f32>(0.0));
        // Specialised rounded-box SDF for the shadow core: identical to
        // sd_rounded_box_power(power = 0), but the straight-edge and interior
        // cases skip length()/sqrt entirely.
        let ps = p - vec2<f32>(in.shadow2.x, in.shadow2.y);
        let sr = select(select(s_radius.x, s_radius.w, ps.y > 0.0),
                        select(s_radius.y, s_radius.z, ps.y > 0.0),
                        ps.x > 0.0);
        let rr = min(sr, min(s_half.x, s_half.y));
        let sq = abs(ps) - s_half + vec2<f32>(rr);
        let sm = max(sq.x, sq.y);
        let ds = select(length(sq), sm, sq.x <= 0.0 || sq.y <= 0.0) - rr;
        let blur = max(in.shadow.x, 0.0);
        // Outside the falloff the coverage is exactly zero; skip the blend
        // entirely. Inside the core it is exactly one, so smoothstep is not
        // needed there either.
        let edge = select(aa, blur, blur > 0.0);
        if (ds >= edge) {
            discard;
        }
        var cov = 1.0;
        if (ds > -edge) {
            if (blur <= 0.0) {
                cov = 1.0 - smoothstep(-aa, aa, ds);
            } else {
                cov = 1.0 - smoothstep(-blur, blur, ds);
            }
        }
        // Intensity pushes the core, opacity dims the whole falloff.
        let lit = min(cov * max(in.shadow2.z, 0.0), 1.0)
                * clamp(in.shadow2.w, 0.0, 1.0);
        let cmask = clip_coverage_v(in, lw, aa);
        return vec4<f32>(in.shadow_color.rgb * lit * cmask,
                         in.shadow_color.a * lit * cmask);
    }

    let d = shape_distance(in.shapev.x, in.shapev, in.radius, p, half);

    let border_w = max(in.params.x, 0.0);
    let body = 1.0 - smoothstep(-aa, aa, d);
    let inner = 1.0 - smoothstep(-border_w - aa, -border_w + aa, d);
    let ring = clamp(body - inner, 0.0, 1.0);

    // A gradient replaces the flat fill; the border keeps its own colour. The
    // ramp is projected on the node's own box, so it follows the painted rect
    // rather than the clipped quad.
    var fill_color = in.color;
    if (in.params.z > 0.0) {
        fill_color = gradient_color_v(in, lw);
    }

    // Progressive border paint: when packed (shape.w > 0.5, rect kind only),
    // the four flat color slots carry stops at 0, p1, p2, 1 and interpolate
    // premultiplied RGBA along the same box-projected axis as the background
    // gradient. Alpha ramps naturally because the colors are premultiplied.
    var border_color = in.border_color;
    if (in.shapev.x < 0.5 && in.shapev.w > 0.5) {
        let p2 = clamp(in.shapev.w - 1.0, 0.0, 1.0);
        let p1 = clamp(in.params.w, 0.0, 1.0);
        let axis = in.grad_axis.zw;
        let local = (in.world - vec2<f32>(in.rect.x, in.rect.y)) /
                    max(size, vec2<f32>(0.0001, 0.0001));
        let t = clamp(dot(local - vec2<f32>(0.5), axis) + 0.5, 0.0, 1.0);
        if (t <= p1) {
            let k = select(0.0, t / max(p1, 0.00001), p1 > 0.00001);
            border_color = mix(in.shadow, in.shadow2, k);
        } else if (t <= p2) {
            border_color = mix(in.shadow2, in.shadow_color,
                               (t - p1) / max(p2 - p1, 0.00001));
        } else {
            border_color = mix(in.shadow_color, in.border_color,
                               (t - p2) / max(1.0 - p2, 0.00001));
        }
    }

    let fill = max(inner, 0.0);
    var rgb = fill_color.rgb * fill + border_color.rgb * ring;
    var a = fill_color.a * fill + border_color.a * ring;

    let cmask = clip_coverage_v(in, lw, aa);
    rgb *= cmask;
    a *= cmask;
    a = clamp(a, 0.0, 1.0);
    rgb = clamp(rgb, vec3<f32>(0.0), vec3<f32>(a));
    return vec4<f32>(rgb, a);
}
