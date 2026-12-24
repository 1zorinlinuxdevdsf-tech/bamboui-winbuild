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

// BamboUI · vibrancy / material composite.
// Runs after the shared blur, over the same backdrop texture, and applies the
// colour grade that turns a plain blur into an iOS/Windows material:
// saturation, brightness, contrast and an optional tint. The vertex stage is
// vs_main from effects.wgsl; this module only replaces the fragment. No color
// or preset lives here: every value comes from Style::Vibrancy.

struct CompositeParams {
    rect: vec4<f32>,
    mask: vec4<f32>,
    uv: vec4<f32>,
    rad: vec4<f32>,
    shape: vec4<f32>,
};

@group(1) @binding(0) var<uniform> composite: CompositeParams;
@group(1) @binding(1) var vib_tex: texture_2d<f32>;
@group(1) @binding(2) var vib_sampler: sampler;

struct VibrancyParams {
    saturation: f32,
    brightness: f32,
    contrast: f32,
    tint_opacity: f32,
    tint: vec4<f32>,
};
@group(1) @binding(3) var<uniform> vib: VibrancyParams;

struct CompositeOut {
    @builtin(position) pos: vec4<f32>,
    @location(0) uv: vec2<f32>,
    @location(1) t: f32,
    @location(2) local: vec2<f32>,
};

@fragment
fn fs_vibrancy(in: CompositeOut) -> @location(0) vec4<f32> {
    let color = textureSample(vib_tex, vib_sampler, in.uv);

    var mask = 1.0;
    if (composite.mask.z > 0.5) {
        let top = composite.mask.x;
        let bottom = composite.mask.y;
        mask = clamp((bottom - in.t) / max(bottom - top, 0.0001), 0.0, 1.0);
    }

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

    var rgb = color.rgb;
    let luma = dot(rgb, vec3<f32>(0.2126, 0.7152, 0.0722));
    rgb = mix(vec3<f32>(luma), rgb, vib.saturation);
    rgb = (rgb - 0.5) * vib.contrast + 0.5 + (vib.brightness - 1.0);
    rgb = mix(rgb, vib.tint.rgb, clamp(vib.tint.a * vib.tint_opacity, 0.0, 1.0));
    rgb = clamp(rgb, vec3<f32>(0.0), vec3<f32>(1.0));

    let a = mask * edge;
    return vec4<f32>(rgb * a, a);
}
