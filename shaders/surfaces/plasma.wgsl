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

// BamboUI shader surface · Plasma (1:1 WGSL port of React Bits Plasma).
// Source: https://github.com/DavidHDev/react-bits/blob/main/src/content/Backgrounds/Plasma/Plasma.jsx
// License: MIT + Commons Clause License Condition v1.0, Copyright (c) 2026 David Haz.
// The original two-pass volume + composite shaders are fused inline: the
// composite math reconstructs density/band exactly from sqrt-encoded values,
// so the fused pass evaluates the same volume directly in float precision.

struct SurfaceUniforms {
    resolution: vec2<f32>,
    rect_size: vec2<f32>,
    time: f32,
    scale: f32,
    pointer: vec2<f32>,
    colors: array<vec4<f32>, 4>,
    params: array<vec4<f32>, 16>,
    pointer_smooth: vec4<f32>,
    pointer_vel: vec4<f32>,
    event: vec4<f32>,
    event_state: vec4<f32>,
    drag: vec4<f32>,
    timing: vec4<f32>,
};
@group(0) @binding(0) var<uniform> u: SurfaceUniforms;
@group(0) @binding(1) var surface_tex: texture_2d<f32>;
@group(0) @binding(2) var surface_sampler: sampler;

struct VSOut {
    @builtin(position) pos: vec4<f32>,
    @location(0) uv: vec2<f32>,
    @location(1) local: vec2<f32>,
};

@vertex
fn vs_main(@builtin(vertex_index) vid: u32) -> VSOut {
    var p = array<vec2<f32>, 3>(vec2<f32>(-1.0, -1.0), vec2<f32>(3.0, -1.0), vec2<f32>(-1.0, 3.0));
    let q = p[vid];
    var out: VSOut;
    out.pos = vec4<f32>(q, 0.0, 1.0);
    out.uv = vec2<f32>(q.x * 0.5 + 0.5, 0.5 - q.y * 0.5);
    out.local = out.uv * u.rect_size;
    return out;
}

const INTRO_SECONDS: f32 = 1.6;

fn hash21(p_in: vec2<f32>) -> f32 {
    var p = fract(p_in * vec2<f32>(123.34, 456.21));
    p += vec2<f32>(dot(p, p + vec2<f32>(45.32)));
    return fract(p.x * p.y);
}

fn smootherstep(edge: f32, x: f32) -> f32 {
    let t = clamp(x / max(edge, 0.0001), 0.0, 1.0);
    return t * t * t * (t * (t * 6.0 - 15.0) + 10.0);
}

fn time_of(clock: f32, direction: f32) -> f32 {
    let t = clock * 0.4;
    if (direction > 1.5) {
        let span = 10.0;
        let segment = (clock - floor(clock / span) * span) / span;
        let eased = segment * segment * (3.0 - 2.0 * segment);
        let even = (i32(floor(clock / span)) & 1) == 0;
        let seg = select(1.0 - eased, eased, even);
        return seg * span * 0.4;
    }
    if (direction > 0.5) { return -t; }
    return t;
}

@fragment
fn fs_main(in: VSOut) -> @location(0) vec4<f32> {
    let speed = u.params[1].x;
    let direction = u.params[1].y;
    let zoom = u.params[1].z;
    let twist = u.params[1].w;
    let wave = u.params[2].x;
    let softness = u.params[2].y;
    let shine = u.params[2].z;
    let brightness = u.params[2].w;
    let grain = u.params[3].x;
    let fade = u.params[3].y;
    let opacity = u.params[3].z;
    let lightMode = u.params[3].w;
    let intro = u.params[4].x;
    let mouseInteractive = u.params[4].y;

    let clock = u.time * speed;
    let introRaw = select(1.0, u.timing.z, intro > 0.5);
    let presence = introRaw * introRaw * (3.0 - 2.0 * introRaw);
    let tTime = time_of(clock, direction) + (1.0 - presence) * 1.4;

    let res = u.resolution;
    let view = u.rect_size;
    // Original gl_FragCoord origins are bottom-left (both volume and composite).
    let frag = vec2<f32>(in.pos.x, res.y - in.pos.y);
    let logical = frag * (view / res);

    // Pointer-driven orbit: the manifest declares a 40/11 spring on the
    // normalized pointer (centered when the pointer is outside), so these
    // deltas are the exact integrated yaw/pitch state the original uses.
    var orbit = vec2<f32>(0.0, 0.0);
    if (mouseInteractive > 0.5) {
        orbit = vec2<f32>((u.pointer_smooth.x - 0.5) * 0.9,
                          (u.pointer_smooth.y - 0.5) * 0.18);
    }

    // ── VOLUME pass ────────────────────────────────────────────────────────
    let c = (logical - 0.5 * view) / zoom;
    var rd = normalize(vec3<f32>(c, view.y));
    var ro = vec3<f32>(0.0, 0.0, -4.0);
    let cy = cos(orbit.x);
    let sy = sin(orbit.x);
    let cx = cos(orbit.y);
    let sx = sin(orbit.y);
    let orbitM = mat3x3<f32>(vec3<f32>(cy, 0.0, -sy), vec3<f32>(0.0, 1.0, 0.0), vec3<f32>(sy, 0.0, cy))
        * mat3x3<f32>(vec3<f32>(1.0, 0.0, 0.0), vec3<f32>(0.0, cx, sx), vec3<f32>(0.0, -sx, cx));
    ro = orbitM * ro;
    rd = orbitM * rd;

    var z = 0.0;
    var density = 0.0;
    var band = 0.0;
    let sharpness = 100.0 - softness * 90.0;
    for (var i = 0; i < 60; i = i + 1) {
        var p = ro + rd * z;
        let s = p;
        let d = p.y - tTime;
        p.x += wave * (1.0 + p.y) * sin(d + p.x * 0.1) * cos(0.34 * d + p.x * 0.05);
        let a = p.y * twist - tTime;
        let rot = mat2x2<f32>(vec2<f32>(cos(a), cos(a + 11.0)),
                              vec2<f32>(cos(a + 33.0), cos(a)));
        let q = rot * p.xz;
        p.x = q.x;
        p.z = q.y;
        let shell = abs(length(q) - 0.25 * (5.0 + s.y)) / 3.0;
        let stepLength = shell + 0.0008;
        z += stepLength;
        let phase = s.y + p.z * 0.5 + s.z - length(s - p);
        let weight = (1.0 + sin(phase + 8.0)) * exp(-shell * sharpness) * stepLength;
        density += weight;
        band += weight * (0.5 + 0.5 * sin(phase * 0.5 + 1.0));
    }

    // ── COMPOSITE pass ─────────────────────────────────────────────────────
    let base = pow(u.params[0].rgb, vec3<f32>(2.2));
    let highlight = base + (vec3<f32>(1.0) - base) * 0.85;
    let tone = 0.2126 * base.x + 0.7152 * base.y + 0.0722 * base.z;
    let depth = min(1.0, 0.16 / max(tone, 0.001));
    let ink = pow(min(vec3<f32>(1.0), base * depth), vec3<f32>(1.0 / 2.2));

    var heatPx = vec2<f32>(0.0);
    var heat = 0.0;
    if (mouseInteractive > 0.5) {
        heatPx = vec2<f32>(u.pointer_smooth.x, 1.0 - u.pointer_smooth.y) * res;
        heat = u.pointer_smooth.z;
    }
    let offset = (frag - heatPx) / res.y;
    let heatAmt = heat * exp(-dot(offset, offset) / 0.05);
    let dens = density * (4.8 * brightness) * presence * (1.0 + heatAmt * 0.35);
    let bnd = clamp(band / max(density, 0.00001), 0.0, 1.0);
    let tint = mix(base, highlight, bnd * 0.35);
    let hdr = tint * dens + highlight * dens * dens * (0.025 * shine);
    let peak = max(hdr.r, max(hdr.g, hdr.b));
    let level = 1.0 - exp(-peak);
    let hot = smoothstep(1.0, 3.0, peak);
    let uv = frag / res;
    let edge = fade * 0.5;
    var mask = smootherstep(edge, uv.x) * smootherstep(edge, 1.0 - uv.x)
        * smootherstep(edge, uv.y) * smootherstep(edge, 1.0 - uv.y);
    mask *= opacity;
    let gr = (hash21(frag + fract(clock * 7.31) * 113.0) - 0.5) * grain;
    if (lightMode > 0.5) {
        let color = mix(ink, vec3<f32>(1.0), hot * 0.75);
        let alpha = clamp(pow(level, 0.8) * 0.9 * (1.0 + gr), 0.0, 1.0) * mask;
        return vec4<f32>(color * alpha, alpha);
    }
    let hue = hdr / max(peak, 0.0001);
    var color = mix(hue * level, vec3<f32>(level), hot * 0.6);
    color = pow(max(color, vec3<f32>(0.0)), vec3<f32>(1.0 / 2.2));
    color = clamp(color + gr * level, vec3<f32>(0.0), vec3<f32>(1.0)) * mask;
    return vec4<f32>(color, max(color.r, max(color.g, color.b)));
}
