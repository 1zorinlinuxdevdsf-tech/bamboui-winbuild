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

// BamboUI · CSS filter chain / backdrop-filter post pass.
// Captures the node's painted region (or the backdrop behind it) and applies
// the declarative FilterList uniformly: color matrices, bounded gaussian blur
// taps and an approximate drop-shadow, masked by the node's rounded corners.
// The vertex stage mirrors effects.wgsl vs_main so the composite bind groups
// and capture service are reused unchanged.

struct Globals {
    resolution: vec2<f32>,
    _pad: vec2<f32>,
};

@group(0) @binding(0) var<uniform> globals: Globals;

struct FilterParams {
    rect: vec4<f32>,   // x, y, w, h in logical px
    mask: vec4<f32>,   // top, bottom, enabled, backdrop flag
    uv: vec4<f32>,     // u0, v0, u1, v1
    rad: vec4<f32>,    // corner radii tl,tr,br,bl in logical px
    shape: vec4<f32>,  // node box x, y, w, h in logical px
    ops: array<vec4<f32>, 7>, // kind, a, b, c
    drop_color: vec4<f32>,    // straight normalized rgba
};

@group(1) @binding(0) var<uniform> params: FilterParams;
@group(1) @binding(1) var filter_tex: texture_2d<f32>;
@group(1) @binding(2) var filter_sampler: sampler;

const QUAD: array<vec2<f32>, 6> = array<vec2<f32>, 6>(
    vec2<f32>(0.0, 0.0), vec2<f32>(1.0, 0.0), vec2<f32>(0.0, 1.0),
    vec2<f32>(1.0, 0.0), vec2<f32>(1.0, 1.0), vec2<f32>(0.0, 1.0),
);

struct FilterOut {
    @builtin(position) pos: vec4<f32>,
    @location(0) uv: vec2<f32>,
    @location(1) t: f32,
    @location(2) local: vec2<f32>,
};

@vertex
fn vs_filter(@builtin(vertex_index) vid: u32) -> FilterOut {
    let q = QUAD[vid];
    let p = params.rect.xy + q * params.rect.zw;
    var out: FilterOut;
    out.pos = vec4<f32>(p.x / globals.resolution.x * 2.0 - 1.0,
                        1.0 - p.y / globals.resolution.y * 2.0, 0.0, 1.0);
    out.uv = mix(params.uv.xy, params.uv.zw, q);
    out.t = q.y;
    out.local = p - params.shape.xy - params.shape.zw * 0.5;
    return out;
}

fn unpremul(c: vec4<f32>) -> vec4<f32> {
    let a = max(c.a, 0.0001);
    return vec4<f32>(c.rgb / a, c.a);
}

fn premul(c: vec4<f32>) -> vec4<f32> {
    let a = clamp(c.a, 0.0, 1.0);
    return vec4<f32>(clamp(c.rgb, vec3<f32>(0.0), vec3<f32>(1.0)) * a, a);
}

fn hue_rotate(rgb: vec3<f32>, deg: f32) -> vec3<f32> {
    let rad = radians(deg);
    let cs = cos(rad);
    let sn = sin(rad);
    let m = mat3x3<f32>(
        vec3<f32>(0.213 + cs * 0.787 - sn * 0.213,
                  0.213 - cs * 0.213 + sn * 0.143,
                  0.213 - cs * 0.213 - sn * 0.787),
        vec3<f32>(0.715 - cs * 0.715 - sn * 0.715,
                  0.715 + cs * 0.285 + sn * 0.140,
                  0.715 - cs * 0.715 + sn * 0.715),
        vec3<f32>(0.072 - cs * 0.072 + sn * 0.928,
                  0.072 - cs * 0.072 - sn * 0.283,
                  0.072 + cs * 0.928 + sn * 0.072));
    return m * rgb;
}

fn sample_blur(uv: vec2<f32>, radius_px: f32) -> vec4<f32> {
    if (radius_px <= 0.05) {
        return textureSample(filter_tex, filter_sampler, uv);
    }
    let region = max(params.rect.zw, vec2<f32>(1.0, 1.0));
    let step = vec2<f32>(params.uv.z - params.uv.x, params.uv.w - params.uv.y) /
               region * max(radius_px, 0.5);
    var acc = textureSample(filter_tex, filter_sampler, uv) * 0.2;
    var total = 0.2;
    // 12-tap ring + 4-tap cross, deterministic and bounded regardless of radius.
    let r = max(radius_px, 1.0);
    for (var i = 0; i < 8; i = i + 1) {
        let ang = f32(i) * 0.78539816;
        let dir = vec2<f32>(cos(ang), sin(ang));
        let w = 0.08;
        acc += textureSample(filter_tex, filter_sampler, uv + dir * step * r) * w;
        total += w;
        acc += textureSample(filter_tex, filter_sampler, uv + dir * step * r * 0.5) * (w * 0.8);
        total += w * 0.8;
    }
    return acc / total;
}

@fragment
fn fs_filter(in: FilterOut) -> @location(0) vec4<f32> {
    var c = textureSample(filter_tex, filter_sampler, in.uv);
    // Color operations in straight alpha, back to premultiplied for output.
    var straight = unpremul(c);
    var blur_px = 0.0;
    var shadow = vec4<f32>(0.0);
    for (var i = 0; i < 7; i = i + 1) {
        let op = params.ops[i];
        let kind = op.x;
        if (kind < 0.5) {
            break;
        } else if (kind < 1.5) {
            blur_px += max(op.y, 0.0);
        } else if (kind < 2.5) {
            straight.rgb *= op.y;
        } else if (kind < 3.5) {
            straight.rgb = (straight.rgb - vec3<f32>(0.5)) * op.y + vec3<f32>(0.5);
        } else if (kind < 4.5) {
            let l = dot(straight.rgb, vec3<f32>(0.2126, 0.7152, 0.0722));
            straight.rgb = mix(vec3<f32>(l), straight.rgb, op.y);
        } else if (kind < 5.5) {
            let l = dot(straight.rgb, vec3<f32>(0.2126, 0.7152, 0.0722));
            straight.rgb = mix(straight.rgb, vec3<f32>(l), clamp(op.y, 0.0, 1.0));
        } else if (kind < 6.5) {
            let sr = dot(straight.rgb, vec3<f32>(0.393, 0.769, 0.189));
            let sg = dot(straight.rgb, vec3<f32>(0.349, 0.686, 0.168));
            let sb = dot(straight.rgb, vec3<f32>(0.272, 0.534, 0.131));
            straight.rgb = mix(straight.rgb, vec3<f32>(sr, sg, sb), clamp(op.y, 0.0, 1.0));
        } else if (kind < 7.5) {
            straight.rgb = hue_rotate(straight.rgb, op.y);
        } else if (kind < 8.5) {
            straight.rgb = mix(straight.rgb, vec3<f32>(1.0) - straight.rgb, clamp(op.y, 0.0, 1.0));
        } else if (kind < 9.5) {
            straight.a *= op.y;
        } else if (kind < 10.5) {
            // drop-shadow: approximate with an offset blurred alpha footprint
            // composited behind the content inside the captured node box.
            let region = max(params.rect.zw, vec2<f32>(1.0, 1.0));
            let uv_per_px = vec2<f32>(params.uv.z - params.uv.x,
                                      params.uv.w - params.uv.y) / region;
            let offset = vec2<f32>(op.y, op.z) * uv_per_px;
            let src = sample_blur(in.uv - offset, max(op.w, 0.0));
            let sa = src.a * params.drop_color.a;
            shadow = vec4<f32>(params.drop_color.rgb * sa, sa);
        }
        straight = vec4<f32>(clamp(straight.rgb, vec3<f32>(0.0), vec3<f32>(1.0)),
                             clamp(straight.a, 0.0, 1.0));
    }
    var result = premul(straight);
    if (blur_px > 0.05) {
        result = sample_blur(in.uv, blur_px);
        // Re-apply the straight-alpha color transform approximation: when a
        // blur is combined with color ops, grade the blurred result too.
        var graded = unpremul(result);
        for (var i = 0; i < 7; i = i + 1) {
            let op = params.ops[i];
            if (op.x < 0.5) { break; }
            if (op.x > 1.5 && op.x < 2.5) { graded.rgb *= op.y; }
            else if (op.x > 2.5 && op.x < 3.5) {
                graded.rgb = (graded.rgb - vec3<f32>(0.5)) * op.y + vec3<f32>(0.5);
            } else if (op.x > 3.5 && op.x < 4.5) {
                let l = dot(graded.rgb, vec3<f32>(0.2126, 0.7152, 0.0722));
                graded.rgb = mix(vec3<f32>(l), graded.rgb, op.y);
            } else if (op.x > 4.5 && op.x < 5.5) {
                let l = dot(graded.rgb, vec3<f32>(0.2126, 0.7152, 0.0722));
                graded.rgb = mix(graded.rgb, vec3<f32>(l), clamp(op.y, 0.0, 1.0));
            } else if (op.x > 6.5 && op.x < 7.5) {
                graded.rgb = hue_rotate(graded.rgb, op.y);
            } else if (op.x > 7.5 && op.x < 8.5) {
                graded.rgb = mix(graded.rgb, vec3<f32>(1.0) - graded.rgb, clamp(op.y, 0.0, 1.0));
            } else if (op.x > 8.5 && op.x < 9.5) {
                graded.a *= op.y;
            }
        }
        result = premul(graded);
    }
    if (shadow.a > 0.001) {
        result = result + shadow * (1.0 - result.a);
    }

    var mask = 1.0;
    if (params.mask.z > 0.5) {
        let top = params.mask.x;
        let bottom = params.mask.y;
        mask = clamp((bottom - in.t) / max(bottom - top, 0.0001), 0.0, 1.0);
    }
    var edge = 1.0;
    let rad = params.rad;
    if (max(max(rad.x, rad.y), max(rad.z, rad.w)) > 0.0) {
        let half = params.shape.zw * 0.5;
        let corner = select(select(rad.x, rad.w, in.local.y > 0.0),
                            select(rad.y, rad.z, in.local.y > 0.0),
                            in.local.x > 0.0);
        let rr = min(corner, min(half.x, half.y));
        let q = abs(in.local) - half + vec2<f32>(rr, rr);
        let d = length(max(q, vec2<f32>(0.0))) + min(max(q.x, q.y), 0.0) - rr;
        let aa = max(fwidth(in.local.x) * 0.5, 0.25);
        edge = 1.0 - smoothstep(-aa, aa, d);
    }
    let a = mask * edge;
    return vec4<f32>(result.rgb * a, result.a * a);
}
