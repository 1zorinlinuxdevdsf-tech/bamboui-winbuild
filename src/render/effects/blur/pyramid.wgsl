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

// Backdrop blur pyramid (dual filter): Jimenez 13-tap downsample chain, then
// a 9-tap tent upsample chain back to half resolution. The level where the up
// chain starts sets the blur width; w crossfades that level with the next
// finer one so an animated frost never steps between integer levels.

@group(0) @binding(0) var src: texture_2d<f32>;
@group(0) @binding(1) var fine: texture_2d<f32>;
@group(0) @binding(2) var smp: sampler;
struct PyrParams {
    w: f32,        // coarse share for the up crossfade
    off: vec2f,    // uv offset of this pass source (scene-direct first down)
    scale: vec2f,  // uv scale of this pass source
    // Source texel step in pre-scale uv space. For a copied region this
    // equals 1/textureDimensions(src); for the scene-direct first down it is
    // 1/region_size so the 13 taps land on the extracted region's texels.
    texel: vec2f,
};
@group(0) @binding(3) var<uniform> u: PyrParams;

struct V {
    @builtin(position) pos: vec4f,
    @location(0) uv: vec2f,
}

const QUAD: array<vec2<f32>, 6> = array<vec2<f32>, 6>(
    vec2<f32>(0.0, 0.0), vec2<f32>(1.0, 0.0), vec2<f32>(0.0, 1.0),
    vec2<f32>(1.0, 0.0), vec2<f32>(1.0, 1.0), vec2<f32>(0.0, 1.0),
);

@vertex
fn vs(@builtin(vertex_index) vid: u32) -> V {
    let q = QUAD[vid];
    var o: V;
    o.pos = vec4f(q.x * 2.0 - 1.0, 1.0 - q.y * 2.0, 0.0, 1.0);
    o.uv = q;
    return o;
}

fn s(uv: vec2f) -> vec4f { return textureSampleLevel(src, smp, uv * u.scale + u.off, 0.0); }

@fragment
fn fs_down(in: V) -> @location(0) vec4f {
    let t = u.texel;
    let uv = in.uv;
    let a = s(uv + t * vec2f(-2.0, -2.0));
    let b = s(uv + t * vec2f(0.0, -2.0));
    let c = s(uv + t * vec2f(2.0, -2.0));
    let d = s(uv + t * vec2f(-1.0, -1.0));
    let e = s(uv + t * vec2f(1.0, -1.0));
    let f = s(uv + t * vec2f(-2.0, 0.0));
    let g = s(uv);
    let h = s(uv + t * vec2f(2.0, 0.0));
    let i = s(uv + t * vec2f(-1.0, 1.0));
    let j = s(uv + t * vec2f(1.0, 1.0));
    let k = s(uv + t * vec2f(-2.0, 2.0));
    let l = s(uv + t * vec2f(0.0, 2.0));
    let m = s(uv + t * vec2f(2.0, 2.0));
    return (d + e + i + j) * 0.125 + (a + b + g + f) * 0.03125 + (b + c + h + g) * 0.03125
         + (f + g + l + k) * 0.03125 + (g + h + m + l) * 0.03125;
}

@fragment
fn fs_up(in: V) -> @location(0) vec4f {
    // Tent (3x3) of the coarser level, at that level's texel spacing.
    let t = u.texel;
    let uv = in.uv;
    var c = s(uv) * 4.0;
    c += (s(uv + vec2f(t.x, 0.0)) + s(uv - vec2f(t.x, 0.0)) + s(uv + vec2f(0.0, t.y)) + s(uv - vec2f(0.0, t.y))) * 2.0;
    c += s(uv + t) + s(uv - t) + s(uv + vec2f(t.x, -t.y)) + s(uv + vec2f(-t.x, t.y));
    c /= 16.0;
    let f = textureSampleLevel(fine, smp, uv, 0.0);
    return mix(f, c, u.w);
}
