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

// BamboUI · image pipeline
// Instanced RGBA quads for full-color SVG icons, raster images and GIF frames.
//
// The texture is straight alpha; the fragment shader premultiplies it and
// applies the per-instance tint. The render pipeline blends One / OneMinusSrcAlpha.

struct Globals {
    resolution: vec2<f32>,
    _pad: vec2<f32>,
};

@group(0) @binding(0) var<uniform> globals: Globals;

struct Image {
    rect: vec4<f32>,   // x, y, w, h (logical px)
    uv: vec4<f32>,     // u0, v0, u1, v1
    tint: vec4<f32>,   // straight rgb + opacity
    clip: vec4<f32>,   // x, y, w, h; w/h <= 0 means no clip
    radius: vec4<f32>, // tl, tr, br, bl; all zero means a plain rectangle
    quad0: vec4<f32>,  // tl.xy, tr.xy projected screen space
    quad1: vec4<f32>,  // br.xy, bl.xy
    quadw: vec4<f32>,  // homogeneous w at the four corners
    xform: vec4<f32>,  // x: 1 = transformed quad
};

@group(0) @binding(1) var<storage, read> images: array<Image>;
@group(0) @binding(2) var image_tex: texture_2d<f32>;
@group(0) @binding(3) var image_sampler: sampler;

// Tint and radii are flat varyings: the fragment shader samples the texture
// and evaluates the corner coverage, never reloading the storage buffer.
struct VSOut {
    @builtin(position) position: vec4<f32>,
    @location(0) world: vec2<f32>,
    @location(1) uv: vec2<f32>,
    @location(2) @interpolate(flat) rect: vec4<f32>,
    @location(3) @interpolate(flat) tint: vec4<f32>,
    @location(4) @interpolate(flat) radius: vec4<f32>,
    @location(5) local: vec2<f32>,
    @location(6) @interpolate(flat) xform: f32,
    @location(7) @interpolate(flat) clipv: vec4<f32>,
};

const QUAD: array<vec2<f32>, 6> = array<vec2<f32>, 6>(
    vec2<f32>(0.0, 0.0), vec2<f32>(1.0, 0.0), vec2<f32>(0.0, 1.0),
    vec2<f32>(1.0, 0.0), vec2<f32>(1.0, 1.0), vec2<f32>(0.0, 1.0),
);

@vertex
fn vs_main(@builtin(vertex_index) vid: u32,
           @builtin(instance_index) iid: u32) -> VSOut {
    let img = images[iid];
    let q = QUAD[vid];

    if (img.xform.x > 0.5) {
        var corner = vec4<f32>(img.quad0.x, img.quad0.y, img.quadw.x, 1.0);
        if (q.x > 0.5 && q.y < 0.5) {
            corner = vec4<f32>(img.quad0.z, img.quad0.w, img.quadw.y, 1.0);
        } else if (q.x > 0.5 && q.y > 0.5) {
            corner = vec4<f32>(img.quad1.x, img.quad1.y, img.quadw.z, 1.0);
        } else if (q.x < 0.5 && q.y > 0.5) {
            corner = vec4<f32>(img.quad1.z, img.quad1.w, img.quadw.w, 1.0);
        }
        let w = max(corner.z, 0.0001);
        let ndc = vec2<f32>((corner.x / globals.resolution.x) * 2.0 - 1.0,
                            1.0 - (corner.y / globals.resolution.y) * 2.0);
        var out: VSOut;
        out.position = vec4<f32>(ndc.x * w, ndc.y * w, 0.0, w);
        out.world = corner.xy;
        out.uv = mix(img.uv.xy, img.uv.zw, q);
        out.rect = img.rect;
        out.tint = img.tint;
        out.radius = img.radius;
        out.local = vec2<f32>(img.rect.x + q.x * img.rect.z,
                              img.rect.y + q.y * img.rect.w);
        out.xform = 1.0;
        out.clipv = img.clip;
        return out;
    }

    var origin = vec2<f32>(img.rect.x, img.rect.y);
    var size = vec2<f32>(img.rect.z, img.rect.w);
    var uv0 = img.uv.xy;
    var uv1 = img.uv.zw;

    if (img.clip.z > 0.0 && img.clip.w > 0.0) {
        let lo = max(origin, vec2<f32>(img.clip.x, img.clip.y));
        let hi = min(origin + size,
                     vec2<f32>(img.clip.x + img.clip.z, img.clip.y + img.clip.w));
        if (hi.x <= lo.x || hi.y <= lo.y) {
            var culled: VSOut;
            culled.position = vec4<f32>(2.0, 2.0, 2.0, 1.0);
            culled.world = vec2<f32>(0.0);
            culled.uv = img.uv.xy;
            culled.rect = img.rect;
            culled.tint = img.tint;
            culled.radius = img.radius;
            culled.local = vec2<f32>(0.0);
            culled.xform = 0.0;
            culled.clipv = img.clip;
            return culled;
        }
        let inv = vec2<f32>(1.0) /
                  max(vec2<f32>(img.rect.z, img.rect.w), vec2<f32>(0.000001, 0.000001));
        uv0 = mix(img.uv.xy, img.uv.zw, (lo - origin) * inv);
        uv1 = mix(img.uv.xy, img.uv.zw, (hi - origin) * inv);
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
    out.rect = img.rect;
    out.tint = img.tint;
    out.radius = img.radius;
    out.local = p;
    out.xform = 0.0;
    out.clipv = img.clip;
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

@fragment
fn fs_main(in: VSOut) -> @location(0) vec4<f32> {
    // Derivatives and texture fetches both require uniform control flow, so
    // they come first and the radius check only skips arithmetic.
    let aa = max(fwidth(in.local.x) * 0.5, 0.25);
    let texel = textureSample(image_tex, image_sampler, in.uv);
    if (in.xform > 0.5 && in.clipv.z > 0.0 && in.clipv.w > 0.0) {
        if (in.world.x < in.clipv.x || in.world.x > in.clipv.x + in.clipv.z ||
            in.world.y < in.clipv.y || in.world.y > in.clipv.y + in.clipv.w) {
            discard;
        }
    }

    // No corner radius: the quad is the shape, so there is no edge to resolve.
    // This is what most raster images and every GIF frame take.
    if (max(max(in.radius.x, in.radius.y),
            max(in.radius.z, in.radius.w)) <= 0.0) {
        let flat_alpha = texel.a * in.tint.a;
        return vec4<f32>(texel.rgb * in.tint.rgb * flat_alpha, flat_alpha);
    }

    let half = vec2<f32>(in.rect.z, in.rect.w) * 0.5;
    let local = in.local - vec2<f32>(in.rect.x, in.rect.y) - half;
    let d = sd_rounded_box(local, half, in.radius);
    let edge = 1.0 - smoothstep(-aa, aa, d);
    let a = texel.a * in.tint.a * edge;
    return vec4<f32>(texel.rgb * in.tint.rgb * a, a);
}
