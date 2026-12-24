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

// BamboUI · border beam / gradient border.
// A conic gradient along the node's rounded outline with an optional bright
// travelling arc and a soft outer glow. Post-content and capture-free: the
// CPU expands the quad by the glow and this shader masks the ring/falloff.
// All parameters and colours come from Style::BorderBeam (no theme or palette
// is hardcoded here).

struct Globals {
    resolution: vec2<f32>,
    _pad: vec2<f32>,
};
@group(0) @binding(0) var<uniform> globals: Globals;

struct BeamParams {
    rect: vec4<f32>,    // expanded quad (logical px)
    shape: vec4<f32>,   // node box (logical px)
    rad: vec4<f32>,     // corner radii tl,tr,br,bl
    beam: vec4<f32>,    // width, glow, glow_strength, time
    motion: vec4<f32>,  // speed, softness, beam amount, angle (radians)
    color_a: vec4<f32>, // gradient start (straight alpha)
    color_b: vec4<f32>, // gradient end
};
@group(1) @binding(0) var<uniform> params: BeamParams;

const QUAD: array<vec2<f32>, 6> = array<vec2<f32>, 6>(
    vec2<f32>(0.0, 0.0), vec2<f32>(1.0, 0.0), vec2<f32>(0.0, 1.0),
    vec2<f32>(1.0, 0.0), vec2<f32>(1.0, 1.0), vec2<f32>(0.0, 1.0));

struct BeamOut {
    @builtin(position) pos: vec4<f32>,
    @location(0) local: vec2<f32>,
};

@vertex
fn vs_beam(@builtin(vertex_index) vid: u32) -> BeamOut {
    let q = QUAD[vid];
    let p = params.rect.xy + q * params.rect.zw;
    var out: BeamOut;
    out.pos = vec4<f32>(p.x / globals.resolution.x * 2.0 - 1.0,
                        1.0 - p.y / globals.resolution.y * 2.0, 0.0, 1.0);
    out.local = p - params.shape.xy - params.shape.zw * 0.5;
    return out;
}

@fragment
fn fs_beam(in: BeamOut) -> @location(0) vec4<f32> {
    let half = max(params.shape.zw * 0.5, vec2<f32>(1.0));
    let p = in.local;
    let rad = params.rad;

    // Rounded-box SDF, same math as the blur/glass composite.
    let corner = select(select(rad.x, rad.w, p.y > 0.0),
                        select(rad.y, rad.z, p.y > 0.0),
                        p.x > 0.0);
    let rr = min(corner, min(half.x, half.y));
    let q = abs(p) - half + vec2<f32>(rr, rr);
    let d = length(max(q, vec2<f32>(0.0))) + min(max(q.x, q.y), 0.0) - rr;

    let width = max(params.beam.x, 0.0);
    let half_w = width * 0.5;
    let aa = max(fwidth(d), 0.5);
    let ring = 1.0 - smoothstep(half_w, half_w + aa, abs(d));

    let glow_r = max(params.beam.y, 0.001);
    var glow = 0.0;
    if (d >= 0.0) {
        glow = params.beam.z * exp(-d / glow_r);
    }
    // Interior pixels far from the outline cannot contribute ring or glow;
    // skip the conic/arc math entirely for them.
    if (ring <= 0.0 && glow <= 0.0) {
        return vec4<f32>(0.0);
    }

    // Angle normalized to the box so the sweep follows the perimeter even on
    // wide or tall nodes. cos() gives a seamless conic ramp.
    let np = p / half;
    let base_angle = atan2(np.y, np.x);
    let phase = base_angle + params.motion.w +
                params.beam.w * params.motion.x * 6.28318530718;
    let cos_phase = cos(phase);
    let t = 0.5 - 0.5 * cos_phase;
    var color = mix(params.color_a.rgb, params.color_b.rgb, t);

    // A single bright arc travelling with the rotation. softness is its
    // angular width divided by the wrapped distance, so 1.0 is very wide.
    // Wrapping by arithmetic avoids a second atan2 + sin + cos per pixel.
    let tau = 6.28318530718;
    let wrapped = phase - tau * round(phase / tau);
    let soft = max(params.motion.y, 0.02);
    let r = wrapped / soft;
    let r2 = r * r;
    var arc = 0.0;
    if (r2 < 64.0) {
        arc = exp(-r2) * clamp(params.motion.z, 0.0, 1.0);
    }
    let bright = mix(color, vec3<f32>(1.0), 0.35) * 1.25;
    color = mix(color, bright, arc);

    let stop_alpha = mix(params.color_a.a, params.color_b.a, t);
    let a = clamp(ring * stop_alpha + glow, 0.0, 1.0);
    return vec4<f32>(clamp(color, vec3<f32>(0.0), vec3<f32>(1.0)) * a, a);
}
