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

// BamboUI shader surface · Galaxy (1:1 WGSL port of React Bits Galaxy).
// Source: https://github.com/DavidHDev/react-bits/blob/main/src/content/Backgrounds/Galaxy/Galaxy.jsx
// License: MIT + Commons Clause License Condition v1.0, Copyright (c) 2026 David Haz.
// Runtime branches replace the PALETTE/REPEL/WARP GLSL defines; all formulas,
// constants, hash, star shapes and layer math are identical.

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
@group(0) @binding(3) var galaxy_state_tex: texture_2d<f32>;

struct SimOut {
    @builtin(position) pos: vec4<f32>,
};

@vertex
fn vs_sim(@builtin(vertex_index) vid: u32) -> SimOut {
    var p = array<vec2<f32>, 3>(vec2<f32>(-1.0, -1.0), vec2<f32>(3.0, -1.0), vec2<f32>(-1.0, 3.0));
    let q = p[vid];
    var out: SimOut;
    out.pos = vec4<f32>(q, 0.0, 1.0);
    return out;
}

// 1x1 state: (depth, warp boost, -, -). clickWarp adds +strength (capped 1.6)
// and decays exp(-dt*1.3), exactly like React Bits Galaxy's frame loop.
@fragment
fn fs_sim(in: SimOut) -> @location(0) vec4<f32> {
    let prev = textureLoad(galaxy_state_tex, vec2<i32>(0, 0), 0);
    let dt = u.timing.y;
    var depth = prev.x;
    var boost = prev.y;
    let intro = u.params[10].z;
    let reveal = u.timing.z;
    if (intro > 0.5 && reveal < 1.0) {
        boost = max(boost, pow(1.0 - reveal, 2.0) * 1.4);
    }
    let starSpeed = u.params[6].x;
    let speed = u.params[6].w;
    let reverse = u.params[10].x;
    let flight = (starSpeed / 10.0) * select(1.0, -1.0, reverse > 0.5);
    depth += dt * flight * speed * (1.0 + boost * 14.0);
    let clickWarp = u.params[11].y;
    if (u.event.w > 0.5 && u.event.w < 1.5 && clickWarp > 0.5) {
        boost = min(1.6, boost + u.event.z);
    }
    boost *= exp(-dt * 1.3);
    if (boost < 0.001) { boost = 0.0; }
    return vec4<f32>(depth, boost, 0.0, 0.0);
}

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

const MAX_LAYERS: i32 = 8;
const MAX_COLORS: i32 = 4;
const INTRO_SECONDS: f32 = 2.2;
const STAR_COLOR_CUTOFF: f32 = 0.2;
const PERIOD: f32 = 3.0;
const MAT45 = mat2x2<f32>(vec2<f32>(0.7071, -0.7071), vec2<f32>(0.7071, 0.7071));

fn Hash21(p_in: vec2<f32>) -> f32 {
    var p = fract(p_in * vec2<f32>(123.34, 456.21));
    p += vec2<f32>(dot(p, p + vec2<f32>(45.32)));
    return fract(p.x * p.y);
}
fn tri(x: f32) -> f32 { return abs(fract(x) * 2.0 - 1.0); }
fn tris(x: f32) -> f32 {
    let t = fract(x);
    return 1.0 - smoothstep(0.0, 1.0, abs(2.0 * t - 1.0));
}
fn trisn(x: f32) -> f32 {
    let t = fract(x);
    return 2.0 * (1.0 - smoothstep(0.0, 1.0, abs(2.0 * t - 1.0))) - 1.0;
}
fn hsv2rgb(c: vec3<f32>) -> vec3<f32> {
    let K = vec4<f32>(1.0, 2.0 / 3.0, 1.0 / 3.0, 3.0);
    let p = abs(fract(c.xxx + K.xyz) * 6.0 - K.www);
    return c.z * mix(K.xxx, clamp(p - K.xxx, vec3<f32>(0.0), vec3<f32>(1.0)), c.y);
}

fn star(uv_in: vec2<f32>, flare: f32, radial: vec2<f32>, invReach: f32,
        starGlow: f32, flareGain: f32, squash: f32, warp: f32) -> f32 {
    var uv = uv_in;
    let along = dot(uv, radial);
    let d = sqrt(max(dot(uv, uv) - squash * along * along, 0.0));
    var m = starGlow / d;
    var rays = smoothstep(0.0, 1.0, 1.0 - abs(uv.x * uv.y * 1000.0));
    m += rays * flare * flareGain;
    uv = MAT45 * uv;
    rays = smoothstep(0.0, 1.0, 1.0 - abs(uv.x * uv.y * 1000.0));
    m += rays * 0.3 * flare * flareGain;
    m *= 1.0 - smoothstep(0.2, 1.0, d * invReach);
    if (warp > 0.0001) {
        m *= mix(1.0, 1.0 - smoothstep(0.55, 1.0, length(uv) * invReach), min(warp * 4.0, 1.0));
    }
    return m;
}

fn star_layer(uv: vec2<f32>, radial: vec2<f32>, repelAt: vec2<f32>, pushCells: f32, spread: f32,
              repelOn: bool, time: f32, gloss: f32, speed: f32, twinkleIntensity: f32,
              colorCount: f32, starGlow: f32, flareGain: f32, squash: f32, warp: f32,
              hueShift: f32, saturation: f32) -> vec3<f32> {
    var col = vec3<f32>(0.0);
    let gv = fract(uv) - vec2<f32>(0.5);
    let id = floor(uv);
    var colors: array<vec3<f32>, 4>;
    for (var ci = 0; ci < MAX_COLORS; ci = ci + 1) { colors[ci] = u.params[ci].rgb; }
    for (var y = -1; y <= 1; y = y + 1) {
        for (var x = -1; x <= 1; x = x + 1) {
            let offset = vec2<f32>(f32(x), f32(y));
            let si = id + offset;
            let seed = Hash21(si);
            let size = fract(seed * 345.32);
            let glossLocal = tri(gloss / (PERIOD * seed + 1.0));
            let flareSize = smoothstep(0.9, 1.0, size) * glossLocal;
            var base = vec3<f32>(0.0);
            if (colorCount > 0.5) {
                let pick = Hash21(si + vec2<f32>(7.0)) * colorCount;
                let idx = i32(min(floor(pick), colorCount - 1.0));
                base = colors[clamp(idx, 0, 3)];
            } else {
                let red = smoothstep(STAR_COLOR_CUTOFF, 1.0, Hash21(si + vec2<f32>(1.0))) + STAR_COLOR_CUTOFF;
                let blu = smoothstep(STAR_COLOR_CUTOFF, 1.0, Hash21(si + vec2<f32>(3.0))) + STAR_COLOR_CUTOFF;
                let grn = min(red, blu) * seed;
                let raw = vec3<f32>(red, grn, blu);
                var hue = atan2(raw.g - raw.r, raw.b - raw.r) / (2.0 * 3.14159) + 0.5;
                hue = fract(hue + hueShift / 360.0);
                let sat = length(raw - vec3<f32>(dot(raw, vec3<f32>(0.299, 0.587, 0.114)))) * saturation;
                let val = max(max(raw.r, raw.g), raw.b);
                base = hsv2rgb(vec3<f32>(hue, sat, val));
            }
            let pad = vec2<f32>(tris(seed * 34.0 + time * speed / 10.0),
                                tris(seed * 38.0 + time * speed / 30.0)) - vec2<f32>(0.5);
            var shift = vec2<f32>(0.0);
            var invReach = 1.0;
            if (repelOn) {
                let away = si + vec2<f32>(0.5) + pad - repelAt;
                let dist = length(away);
                let q = dist * spread;
                let cells = pushCells * exp(-q * q);
                let moved = cells * inverseSqrt(1.0 + cells * cells * 2.78);
                shift = away * (moved / max(dist, 0.0001));
                invReach = 1.0 / (1.0 - moved);
            }
            let st = star(gv - offset - pad - shift, flareSize, radial, invReach, starGlow, flareGain, squash, warp);
            var twinkle = trisn(time * speed + seed * 6.2831) * 0.5 + 1.0;
            twinkle = mix(1.0, twinkle, twinkleIntensity);
            col += vec3<f32>(st * twinkle * size) * base;
        }
    }
    return col;
}

@fragment
fn fs_main(in: VSOut) -> @location(0) vec4<f32> {
    let focal = vec2<f32>(u.params[5].x, u.params[5].y);
    let rotation = vec2<f32>(u.params[5].z, u.params[5].w);
    let starSpeed = u.params[6].x;
    let density = max(u.params[6].y, 0.01);
    let hueShift = u.params[6].z;
    let speed = u.params[6].w;
    let glowIntensity = u.params[7].x;
    let saturation = u.params[7].y;
    let mouseRepulsion = u.params[7].z;
    let repulsionStrength = u.params[7].w;
    let twinkleIntensity = u.params[8].x;
    let rotationSpeed = u.params[8].y;
    let autoCenterRepulsion = u.params[8].z;
    let transparent = u.params[8].w;
    let lightMode = u.params[9].x;
    let starSize = u.params[9].y;
    let flareIntensity = u.params[9].z;
    let layers = i32(clamp(round(u.params[9].w), 2.0, 8.0));
    let reverse = u.params[10].x;
    let opacity = u.params[10].y;
    let intro = u.params[10].z;
    let mouseInteraction = u.params[10].w;
    let colorCount = clamp(round(u.params[11].x), 0.0, 4.0);

    let res = u.resolution;
    let frag = vec2<f32>(in.pos.x, res.y - in.pos.y);
    let time = u.time;
    let flight = (starSpeed / 10.0) * select(1.0, -1.0, reverse > 0.5);
    let gloss = time * flight;
    let sim_state = textureLoad(galaxy_state_tex, vec2<i32>(0, 0), 0);
    let depth = sim_state.x;
    let boost = sim_state.y;
    let angle = time * rotationSpeed;

    let introRaw = select(1.0, u.timing.z, intro > 0.5);
    let fade = min(1.0, introRaw / 0.35);
    let reveal = fade * fade * (3.0 - 2.0 * fade);

    let focalPx = focal * res;
    var uv = (frag - focalPx) / res.y;
    let mouse = u.pointer_smooth.xy;
    let activeAmt = select(0.0, u.pointer_smooth.z, mouseInteraction > 0.5);
    let mouseNorm = mouse - vec2<f32>(0.5);

    let repelEnabled = autoCenterRepulsion > 0.0 || (mouseRepulsion > 0.5 && repulsionStrength > 0.0 && activeAmt > 0.0);
    var repelAt = vec2<f32>(0.0);
    var strength = 0.0;
    var push = 0.0;
    if (autoCenterRepulsion > 0.0) {
        strength = autoCenterRepulsion;
        push = strength * 0.05;
    } else if (mouseRepulsion > 0.5 && repelEnabled) {
        repelAt = (mouse * res - focalPx) / res.y;
        strength = max(repulsionStrength, 0.0);
        push = strength * 0.05 * activeAmt;
    } else {
        uv += mouseNorm * 0.1 * activeAmt;
    }
    let radius = 0.16 + 0.04 * strength;

    var radial = select(vec2<f32>(1.0, 0.0), normalize(uv), length(uv) > 0.0001);
    let ca = cos(angle);
    let sa = sin(angle);
    let turn = mat2x2<f32>(vec2<f32>(ca, -sa), vec2<f32>(sa, ca));
    let rotM = mat2x2<f32>(vec2<f32>(rotation.x, -rotation.y), vec2<f32>(rotation.y, rotation.x));
    uv = rotM * (turn * uv);
    radial = rotM * (turn * radial);
    repelAt = rotM * (turn * repelAt);

    let starGlow = 0.05 * glowIntensity * starSize / pow(1.0 + boost * 5.0, 0.6);
    let flareGain = glowIntensity * flareIntensity;
    let squash = 1.0 - 1.0 / pow(1.0 + boost * 5.0, 2.0);
    let warp = boost;

    var col = vec3<f32>(0.0);
    let layersF = f32(layers);
    for (var k = 0; k < MAX_LAYERS; k = k + 1) {
        if (k >= layers) { break; }
        let i = f32(k) / layersF;
        let dpt = fract(i + depth);
        let scale = mix(20.0 * density, 0.5 * density, dpt);
        let fadeL = dpt * (1.0 - smoothstep(0.9, 1.0, dpt));
        let offset = vec2<f32>(i * 453.32);
        col += star_layer(uv * scale + offset, radial, repelAt * scale + offset, push * scale,
                          1.0 / (scale * radius), repelEnabled, time, gloss, speed,
                          twinkleIntensity, colorCount, starGlow, flareGain, squash, warp,
                          hueShift, saturation) * fadeL;
    }
    col *= reveal;

    let mode_dark = select(0.0, 1.0, transparent > 0.5);
    let mode_light = select(2.0, 3.0, transparent > 0.5);
    let mode = select(mode_dark, mode_light, lightMode > 0.5);
    let background = u.params[4].rgb;
    if (mode > 1.5) {
        let lit = col * smoothstep(0.0, 0.3, length(col));
        let energy = max(max(lit.r, lit.g), lit.b);
        let tint = lit / max(energy, 0.0001);
        let ink = tint * (0.16 / max(dot(tint, vec3<f32>(0.2126, 0.7152, 0.0722)), 0.16));
        let coverage = pow(min(energy * 1.3, 1.0), 1.3) * 0.92 * opacity;
        if (mode > 2.5) { return vec4<f32>(ink * coverage, coverage); }
        return vec4<f32>(mix(background, ink, coverage), 1.0);
    }
    if (mode > 0.5) {
        let alpha = min(smoothstep(0.0, 0.3, length(col)), 1.0) * opacity;
        return vec4<f32>(col * alpha, alpha);
    }
    return vec4<f32>(mix(background, col, opacity), 1.0);
}
