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

// BamboUI · grain + ordered dithering.
// The vertex stage is vs_main from effects.wgsl (same composite bind groups),
// so this module only replaces the fragment: it samples the region captured
// after the node's own content was painted, adds procedural film grain and,
// when requested, quantizes with a 4x4 Bayer matrix to break gradient bands.
// mask.x = intensity, mask.y = cell size in device px,
// mask.z = dither 0..1, mask.w = time (seconds * speed).

struct CompositeParams {
    rect: vec4<f32>,
    mask: vec4<f32>,
    uv: vec4<f32>,
    rad: vec4<f32>,
    shape: vec4<f32>,
};

@group(1) @binding(0) var<uniform> composite: CompositeParams;
@group(1) @binding(1) var grain_tex: texture_2d<f32>;
@group(1) @binding(2) var grain_sampler: sampler;

struct CompositeOut {
    @builtin(position) pos: vec4<f32>,
    @location(0) uv: vec2<f32>,
    @location(1) t: f32,
    @location(2) local: vec2<f32>,
};

fn hash21(p: vec2<f32>) -> f32 {
    var p3 = fract(vec3<f32>(p.xyx) * 0.1031);
    p3 += dot(p3, p3.yzx + 33.33);
    return fract((p3.x + p3.y) * p3.z);
}

fn bayer4(p: vec2<u32>) -> f32 {
    var m: array<f32, 16> = array<f32, 16>(
        0.0, 8.0, 2.0, 10.0,
        12.0, 4.0, 14.0, 6.0,
        3.0, 11.0, 1.0, 9.0,
        15.0, 7.0, 13.0, 5.0);
    return m[(p.y % 4u) * 4u + (p.x % 4u)] / 16.0;
}

@fragment
fn fs_grain(in: CompositeOut) -> @location(0) vec4<f32> {
    let base = textureSample(grain_tex, grain_sampler, in.uv);

    // Rounded corners exactly like the blur composite: the quad is a
    // rectangle, the node may not be.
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

    let intensity = clamp(composite.mask.x, 0.0, 1.0);
    let cell = max(1.0, composite.mask.y);
    let dither = clamp(composite.mask.z, 0.0, 1.0);
    let time = composite.mask.w;

    // One random value per noise cell, animated by shifting the cell id.
    let cell_id = floor(in.pos.xy / cell) + vec2<f32>(time * 37.0, time * 17.0);
    let noise = hash21(cell_id) - 0.5;
    var rgb = base.rgb + vec3<f32>(noise * intensity);

    if (dither > 0.0001) {
        // Reducing the level count is what makes banding disappear; the
        // ordered matrix spreads the quantization error instead of leaving
        // hard steps.
        let levels = mix(256.0, 6.0, pow(dither, 0.35));
        let b = bayer4(vec2<u32>(in.pos.xy)) - 0.5;
        rgb = floor(rgb * levels + b + 0.5) / levels;
    }

    let a = edge;
    return vec4<f32>(clamp(rgb, vec3<f32>(0.0), vec3<f32>(1.0)) * a, a);
}
