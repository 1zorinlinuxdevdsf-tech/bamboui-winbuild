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

// BamboUI · effects pipeline
// Backdrop blur (separable gaussian), masked composite and fullscreen blit.
// The backdrop is copied out of the frame target, blurred in two passes and
// blended back with an optional vertical gradient mask, exactly like CSS
// backdrop-filter + mask-image in a browser.

struct Globals {
    resolution: vec2<f32>,
    _pad: vec2<f32>,
};

@group(0) @binding(0) var<uniform> globals: Globals;

// ── blur ────────────────────────────────────────────────────────────────────
struct BlurParams {
    sigma: f32,
    dir_x: f32, // texel step of the pass axis
    dir_y: f32,
    // 0 = gaussian kernel, 1 = Skia-style triple box approximation.
    mode: f32,
};

@group(0) @binding(0) var<uniform> blur: BlurParams;
@group(0) @binding(1) var blur_tex: texture_2d<f32>;
@group(0) @binding(2) var blur_sampler: sampler;

// ── composite ───────────────────────────────────────────────────────────────
struct CompositeParams {
    rect: vec4<f32>, // x, y, w, h in logical px
    mask: vec4<f32>, // top, bottom (quad-normalized), enabled, unused
    uv: vec4<f32>,   // u0, v0, u1, v1
    rad: vec4<f32>,  // corner radii tl,tr,br,bl in logical px
    shape: vec4<f32>, // node box x, y, w, h in logical px
};

@group(1) @binding(0) var<uniform> composite: CompositeParams;
@group(1) @binding(1) var composite_tex: texture_2d<f32>;
@group(1) @binding(2) var composite_sampler: sampler;

const QUAD: array<vec2<f32>, 6> = array<vec2<f32>, 6>(
    vec2<f32>(0.0, 0.0), vec2<f32>(1.0, 0.0), vec2<f32>(0.0, 1.0),
    vec2<f32>(1.0, 0.0), vec2<f32>(1.0, 1.0), vec2<f32>(0.0, 1.0),
);

struct BlurOut {
    @builtin(position) pos: vec4<f32>,
    @location(0) uv: vec2<f32>,
};

@vertex
fn vs_blur(@builtin(vertex_index) vid: u32) -> BlurOut {
    let q = QUAD[vid];
    var out: BlurOut;
    out.pos = vec4<f32>(q.x * 2.0 - 1.0, 1.0 - q.y * 2.0, 0.0, 1.0);
    out.uv = q;
    return out;
}

@fragment
fn fs_blur(in: BlurOut) -> @location(0) vec4<f32> {
    let sigma = max(blur.sigma, 0.0001);
    // Strided kernel: for wide blurs two adjacent taps are nearly the same
    // weight, so sampling every `stride` texels with a capped tap count keeps
    // the gaussian shape at a quarter of the texture fetches. This is the
    // same idea as Chromium's downsampled backdrop blur, without the extra
    // render targets.
    var acc = vec4<f32>(0.0);
    var total = 0.0;
    if (blur.mode > 0.5) {
        // Skia applies three successive box blurs; their convolution is a
        // piecewise-quadratic kernel, evaluated here in one pass. `width`
        // solves the variance of three uniform sums: 3 * w^2 / 12 = sigma^2.
        let width = sqrt(12.0 * sigma * sigma);
        let taps = i32(min(ceil(width * 1.5), 64.0));
        let dir = vec2<f32>(blur.dir_x, blur.dir_y);
        for (var i = -taps; i <= taps; i = i + 1) {
            let t = abs(f32(i));
            let a = max(t + 1.5 * width, 0.0);
            let b = max(t + 0.5 * width, 0.0);
            let c = max(t - 0.5 * width, 0.0);
            let d = max(t - 1.5 * width, 0.0);
            let weight =
                (a * a - 3.0 * b * b + 3.0 * c * c - d * d) / (2.0 * width * width * width);
            acc += textureSample(blur_tex, blur_sampler, in.uv + dir * f32(i)) * weight;
            total += weight;
        }
        return acc / total;
    }
    let stride = max(1.0, floor(sigma * 0.5));
    let radius = i32(min(ceil(sigma * 3.0 / stride), 24.0));
    let dir = vec2<f32>(blur.dir_x, blur.dir_y) * stride;
    let denom = 2.0 * sigma * sigma;
    for (var i = -radius; i <= radius; i = i + 1) {
        let fi = f32(i) * stride;
        let weight = exp(-fi * fi / denom);
        acc += textureSample(blur_tex, blur_sampler, in.uv + dir * f32(i)) * weight;
        total += weight;
    }
    return acc / total;
}

// ── composite / blit ───────────────────────────────────────────────────────
struct CompositeOut {
    @builtin(position) pos: vec4<f32>,
    @location(0) uv: vec2<f32>,
    @location(1) t: f32, // 0 at the top of the quad, 1 at the bottom
    @location(2) local: vec2<f32>, // position relative to the node box centre
};

@vertex
fn vs_main(@builtin(vertex_index) vid: u32) -> CompositeOut {
    let q = QUAD[vid];
    let p = composite.rect.xy + q * composite.rect.zw;
    var out: CompositeOut;
    out.pos = vec4<f32>(p.x / globals.resolution.x * 2.0 - 1.0,
                       1.0 - p.y / globals.resolution.y * 2.0, 0.0, 1.0);
    out.uv = mix(composite.uv.xy, composite.uv.zw, q);
    out.t = q.y;
    out.local = p - composite.shape.xy - composite.shape.zw * 0.5;
    return out;
}

@fragment
fn fs_main(in: CompositeOut) -> @location(0) vec4<f32> {
    let color = textureSample(composite_tex, composite_sampler, in.uv);
    var mask = 1.0;
    if (composite.mask.z > 0.5) {
        // Linear alpha ramp, matching CSS mask-image: opaque above the first
        // stop, fading to transparent at the second one.
        let top = composite.mask.x;
        let bottom = composite.mask.y;
        mask = clamp((bottom - in.t) / max(bottom - top, 0.0001), 0.0, 1.0);
    }
    // Rounded corners: the quad is rectangular, so without this the blur
    // spills square over a container whose corners are rounded.
    var edge = 1.0;
    let rad = composite.rad;
    if (max(max(rad.x, rad.y), max(rad.z, rad.w)) > 0.0) {
        let half = composite.shape.zw * 0.5;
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
    return vec4<f32>(color.rgb * a, color.a * a);
}
