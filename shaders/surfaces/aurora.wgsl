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

// BamboUI shader surface · Aurora (1:1 WGSL port of React Bits Aurora).
// Source: https://github.com/DavidHDev/react-bits/blob/main/src/content/Backgrounds/Aurora/Aurora.jsx
// License: MIT + Commons Clause License Condition v1.0, Copyright (c) 2026 David Haz.
// Same snoise2, OKLCH stop ramp, smootherstep, 3 stacked layers and output dither.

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

const MAX_STOPS: i32 = 5;
const MAX_LAYERS: i32 = 3;
const PI: f32 = 3.141592653589793;
const INTRO_SECONDS: f32 = 2.4;

fn mod289(x: vec3<f32>) -> vec3<f32> {
    return x - 289.0 * floor(x / 289.0);
}
fn mod289f(x: f32) -> f32 {
    return x - 289.0 * floor(x / 289.0);
}

fn permute(x: vec3<f32>) -> vec3<f32> {
    return mod289(((x * 34.0) + vec3<f32>(1.0)) * x);
}

fn snoise(v: vec2<f32>) -> f32 {
    let C = vec4<f32>(0.211324865405187, 0.366025403784439, -0.577350269189626, 0.024390243902439);
    var i = floor(v + vec2<f32>(dot(v, C.yy)));
    let x0 = v - i + vec2<f32>(dot(i, C.xx));
    let i1 = select(vec2<f32>(0.0, 1.0), vec2<f32>(1.0, 0.0), x0.x > x0.y);
    var x12 = vec4<f32>(x0.x, x0.y, x0.x, x0.y) + vec4<f32>(C.x, C.x, C.z, C.z);
    x12 = vec4<f32>(x12.x - i1.x, x12.y - i1.y, x12.z, x12.w);
    i = vec2<f32>(mod289f(i.x), mod289f(i.y));
    let p = permute(permute(vec3<f32>(i.y + vec3<f32>(0.0, i1.y, 1.0)) + vec3<f32>(i.x) + vec3<f32>(0.0, i1.x, 1.0)));
    let m0 = max(0.5 - vec3<f32>(dot(x0, x0), dot(x12.xy, x12.xy), dot(x12.zw, x12.zw)), vec3<f32>(0.0));
    var m = m0 * m0;
    m = m * m;
    let x = 2.0 * fract(p * C.www) - vec3<f32>(1.0);
    let h = abs(x) - vec3<f32>(0.5);
    let ox = floor(x + vec3<f32>(0.5));
    let a0 = x - ox;
    m = m * (vec3<f32>(1.79284291400159) - vec3<f32>(0.85373472095314) * (a0 * a0 + h * h));
    var g = vec3<f32>(0.0);
    g.x = a0.x * x0.x + h.x * x0.y;
    g.y = a0.y * x12.x + h.y * x12.y;
    g.z = a0.z * x12.z + h.z * x12.w;
    return 130.0 * dot(m, g);
}

fn smootherstep(edge0: f32, edge1: f32, x: f32) -> f32 {
    let t = clamp((x - edge0) / (edge1 - edge0), 0.0, 1.0);
    return t * t * t * (t * (t * 6.0 - 15.0) + 10.0);
}

fn oklab_to_linear(c: vec3<f32>) -> vec3<f32> {
    var l = c.x + 0.3963377774 * c.y + 0.2158037573 * c.z;
    var m = c.x - 0.1055613458 * c.y - 0.0638541728 * c.z;
    var s = c.x - 0.0894841775 * c.y - 1.2914855480 * c.z;
    l = l * l * l;
    m = m * m * m;
    s = s * s * s;
    return vec3<f32>(
        4.0767416621 * l - 3.3077115913 * m + 0.2309699292 * s,
        -1.2684380046 * l + 2.6097574011 * m - 0.3413193965 * s,
        -0.0041960863 * l - 0.7034186147 * m + 1.7076147010 * s);
}

fn to_srgb(c_in: vec3<f32>) -> vec3<f32> {
    let c = clamp(c_in, vec3<f32>(0.0), vec3<f32>(1.0));
    let lo = c * 12.92;
    let hi = 1.055 * pow(c, vec3<f32>(1.0 / 2.4)) - vec3<f32>(0.055);
    return select(lo, hi, c >= vec3<f32>(0.0031308));
}

fn to_oklch(rgb: vec3<f32>) -> vec3<f32> {
    let lin = select(pow((rgb + vec3<f32>(0.055)) / 1.055, vec3<f32>(2.4)),
                     rgb / 12.92, rgb <= vec3<f32>(0.04045));
    let l = pow(max(0.4122214708 * lin.x + 0.5363325363 * lin.y + 0.0514459929 * lin.z, 0.0), 1.0 / 3.0);
    let m = pow(max(0.2119034982 * lin.x + 0.6806995451 * lin.y + 0.1073969566 * lin.z, 0.0), 1.0 / 3.0);
    let s = pow(max(0.0883024619 * lin.x + 0.2817188376 * lin.y + 0.6299787005 * lin.z, 0.0), 1.0 / 3.0);
    let lab = vec3<f32>(
        0.2104542553 * l + 0.7936177850 * m - 0.0040720468 * s,
        1.9779984951 * l - 2.4285922050 * m + 0.4505937099 * s,
        0.0259040371 * l + 0.7827717662 * m - 0.8086757660 * s);
    return vec3<f32>(lab.x, sqrt(lab.y * lab.y + lab.z * lab.z), atan2(lab.z, lab.y));
}

fn hash21(p_in: vec2<f32>) -> f32 {
    var p = fract(p_in * vec2<f32>(123.34, 456.21));
    p += vec2<f32>(dot(p, p + vec2<f32>(45.32)));
    return fract(p.x * p.y);
}

@fragment
fn fs_main(in: VSOut) -> @location(0) vec4<f32> {
    let amplitude = u.params[5].x;
    let blend = u.params[5].y;
    let height = u.params[5].z;
    let scale = u.params[5].w;
    let glowAmt = u.params[6].x;
    let brightness = u.params[6].y;
    let layers = i32(clamp(round(u.params[6].z), 1.0, 3.0));
    let flip = u.params[6].w;
    let speed = u.params[7].x;
    let opacity = u.params[7].y;
    let stopCount = clamp(i32(round(u.params[7].z)), 1, 5);
    let lightMode = u.params[7].w;
    let intro = u.params[8].x;
    let mouseInteraction = u.params[8].y;

    // Original shader receives gl_FragCoord (bottom-left WebGL origin).
    let frag = vec2<f32>(in.pos.x, u.resolution.y - in.pos.y);
    let res = u.resolution;

    var stops: array<vec3<f32>, 5>;
    let raw0 = to_oklch(u.params[0].rgb);
    let raw1 = to_oklch(u.params[1].rgb);
    let raw2 = to_oklch(u.params[2].rgb);
    let raw3 = to_oklch(u.params[3].rgb);
    let raw4 = to_oklch(u.params[4].rgb);
    stops[0] = raw0; stops[1] = raw1; stops[2] = raw2; stops[3] = raw3; stops[4] = raw4;
    if (stopCount <= 1) {
        stops[0] = raw0;
        stops[1] = raw0;
    }
    // unwrapHues()
    var prevHue = 0.0;
    var found = false;
    for (var i = 0; i < MAX_STOPS; i = i + 1) {
        if (i >= stopCount) { break; }
        if (!found && stops[i].y > 0.02) {
            prevHue = stops[i].z;
            found = true;
        }
    }
    if (!found) { prevHue = 0.0; }
    for (var i = 0; i < MAX_STOPS; i = i + 1) {
        if (i >= stopCount) { break; }
        var hue = prevHue;
        if (stops[i].y > 0.02) { hue = stops[i].z; }
        while (hue - prevHue > PI) { hue -= PI * 2.0; }
        while (hue - prevHue < -PI) { hue += PI * 2.0; }
        prevHue = hue;
        stops[i] = vec3<f32>(stops[i].x, stops[i].y, hue);
    }
    let maxStop = max(2, stopCount);

    let y0 = 1.0 - frag.y / res.y;
    let y = mix(y0, 1.0 - y0, flip);
    let ux = frag.x / res.x;
    let X = (frag.x - res.x * 0.5) / res.y;
    let t = u.time * speed;

    var ptrX = 0.0;
    var reachAmt = 0.0;
    if (mouseInteraction > 0.5) {
        ptrX = (u.pointer_smooth.x - 0.5) * (u.rect_size.x / max(u.rect_size.y, 1.0));
        reachAmt = u.pointer_smooth.z;
    }
    let reach = reachAmt * exp(-pow((X - ptrX) / 0.38, 2.0));

    var glow = vec3<f32>(0.0);
    var cover = 0.0;
    for (var k = 0; k < MAX_LAYERS; k = k + 1) {
        if (k >= layers) { break; }
        let layer = f32(k);
        let seed = layer * 13.7;
        let pace = t * (1.0 - layer * 0.18);
        let warp = snoise(vec2<f32>(X * 0.45 * scale + pace * 0.02 + seed, pace * 0.05 + seed));
        let wave = snoise(vec2<f32>(X * 0.75 * scale + warp * 0.35 - pace * 0.03 + seed, pace * 0.07 - seed)) * 0.72
            + snoise(vec2<f32>(X * 1.6 * scale + warp * 0.5 + pace * 0.04 - seed, pace * 0.1 + seed * 0.5)) * 0.28;
        var hem = height + layer * 0.07 + wave * 0.15 * amplitude;
        hem += reach * 0.08 * select(0.4, 1.0, layer < 0.5);
        let revealRaw = select(1.0, u.timing.z, intro > 0.5);
        let reveal = 1.0 - pow(1.0 - revealRaw, 3.0);
        hem = mix(-0.25, hem, reveal);

        let soft = (0.04 + blend * 0.16) * (1.0 + layer * 0.9);
        let rise = hem - y;
        let low = -soft - glowAmt * 0.14;
        let high = 0.26 + soft * 0.6;
        let body = pow(max(smootherstep(low, high, rise), 0.0), 1.5 + glowAmt * 0.6);
        let lobes = 0.86 + 0.14 * snoise(vec2<f32>(X * 0.9 * scale - pace * 0.025 + seed, y * 0.3 + pace * 0.04));
        let alpha = clamp(body * lobes * select(0.32 / max(layer, 1.0), 1.0, layer < 0.5) * (1.0 + reach * 0.25 * smootherstep(0.9, 0.0, abs(y - hem))), 0.0, 1.0);

        let ti = clamp(ux + 0.05 * sin(pace * 0.08 + layer * 2.3) + layer * 0.1 + max(rise, 0.0) * 0.05, 0.0, 1.0);
        let x = ti * f32(maxStop - 1);
        let idx = i32(min(floor(x), f32(maxStop - 2)));
        var f = x - f32(idx);
        f = f * f * (3.0 - 2.0 * f);
        var lch = mix(stops[clamp(idx, 0, 3)], stops[clamp(idx + 1, 1, 4)], f);
        lch.x = mix(lch.x, min(lch.x, 0.7), lightMode);
        let tint = to_srgb(oklab_to_linear(vec3<f32>(lch.x, lch.y * cos(lch.z), lch.y * sin(lch.z))));

        glow = 1.0 - (1.0 - glow) * (1.0 - tint * alpha);
        cover = 1.0 - (1.0 - cover) * (1.0 - alpha);
    }

    let revealRawOut = select(1.0, u.timing.z, intro > 0.5);
    let revealOut = 1.0 - pow(1.0 - revealRawOut, 3.0);
    let fade = smootherstep(0.0, 0.7, revealOut) * opacity;
    let strength = clamp(brightness, 0.0, 2.0);
    glow *= fade * min(strength, 1.0);
    cover *= fade * min(strength, 1.0);
    glow = 1.0 - pow(1.0 - clamp(glow, vec3<f32>(0.0), vec3<f32>(1.0)), vec3<f32>(max(strength, 1.0)));
    let dither = (hash21(frag) - 0.5) / 255.0;

    if (lightMode > 0.5) {
        let tint = select(vec3<f32>(0.0), glow / max(cover, 0.0001), cover > 0.0001);
        cover = cover * smootherstep(0.0, 0.25, cover);
        let alpha = cover * 0.7;
        return vec4<f32>(tint * alpha + dither, clamp(alpha + dither, 0.0, 1.0));
    }
    return vec4<f32>(glow + dither, clamp(cover + dither, 0.0, 1.0));
}
