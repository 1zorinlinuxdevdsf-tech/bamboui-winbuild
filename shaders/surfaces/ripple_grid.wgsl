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

// BamboUI shader surface · RippleGrid (1:1 WGSL port of React Bits RippleGrid).
// Source: https://github.com/DavidHDev/react-bits/blob/main/src/content/Backgrounds/RippleGrid/RippleGrid.jsx
// License: MIT + Commons Clause License Condition v1.0, Copyright (c) 2026 David Haz.
// The 13x1 RGBA16F state texture stores up to 12 persistent ripples
// (x, y, age, strength) plus a control texel (prev pointer x/y, drag travel,
// next auto-ripple time). Click and travel ripples are spawned by the sim pass
// with the original thresholds; the final pass evaluates the grid SDF.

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
@group(0) @binding(3) var ripple_state_tex: texture_2d<f32>;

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

const MAX_RIPPLES: i32 = 12;
const CONTROL_TEXEL: i32 = 12;
const INTRO_SECONDS: f32 = 1.6;
const PI: f32 = 3.141592653589793;

fn smootherstep(edge: f32, x: f32) -> f32 {
    let t = clamp(x / max(edge, 0.0001), 0.0, 1.0);
    return t * t * t * (t * (t * 6.0 - 15.0) + 10.0);
}

fn hash21(p_in: vec2<f32>) -> f32 {
    var p = fract(p_in * vec2<f32>(123.34, 456.21));
    p += vec2<f32>(dot(p, p + vec2<f32>(45.32)));
    return fract(p.x * p.y);
}

// Same screen-to-plane projection as the original RippleGrid toPlane().
fn to_plane_norm(norm: vec2<f32>, view: vec2<f32>, tiltDeg: f32) -> vec2<f32> {
    let sx = norm.x * view.x - view.x * 0.5;
    let sy = view.y * 0.5 - norm.y * view.y;
    let tilt = tiltDeg * PI / 180.0;
    if (tilt > 0.0001) {
        let focal = view.y * 1.15;
        let depth = focal + sy * tan(tilt);
        if (depth <= focal * 0.05) { return vec2<f32>(0.0); }
        let scale = focal / depth;
        return vec2<f32>(sx * scale, (sy * scale) / cos(tilt));
    }
    return vec2<f32>(sx, sy);
}

struct SpawnInfo {
    valid: bool,
    x: f32,
    y: f32,
    age: f32,
    strength: f32,
    slot: i32,
    next_auto: f32,
    prev_x: f32,
    prev_y: f32,
    travel: f32,
};

fn compute_spawn() -> SpawnInfo {
    var info: SpawnInfo;
    let view = u.rect_size;
    let cellSize = u.params[1].y;
    let rippleSpeed = u.params[2].y;
    let autoRipple = u.params[2].w;
    let rippleInterval = max(u.params[3].x, 0.3);
    let tiltDeg = u.params[3].y;
    let clickRipple = u.params[5].x;
    let dt = u.timing.y;
    let time = u.timing.x;
    let lifetime = 9.0 / max(0.2, rippleSpeed);

    let ctrl = textureLoad(ripple_state_tex, vec2<i32>(CONTROL_TEXEL, 0), 0);
    let fresh = ctrl.w == 0.0;
    info.prev_x = ctrl.x;
    info.prev_y = ctrl.y;
    info.travel = ctrl.z;
    info.next_auto = select(ctrl.w, 0.4, fresh);
    info.valid = false;
    info.slot = -1;
    info.x = 0.0;
    info.y = 0.0;
    info.age = 0.0;
    info.strength = 0.0;

    // Choose the oldest (or first expired) ripple slot deterministically.
    var best_slot = 0;
    var best_age = -1.0;
    for (var i = 0; i < MAX_RIPPLES; i = i + 1) {
        let r = textureLoad(ripple_state_tex, vec2<i32>(i, 0), 0);
        let expired = r.z >= lifetime || r.w <= 0.0;
        if (expired) { best_slot = i; best_age = 1e9; break; }
        if (r.z > best_age) { best_age = r.z; best_slot = i; }
    }

    let clickEvent = u.event.w > 0.5 && u.event.w < 1.5;
    if (fresh && u.params[4].z > 0.5 && time < lifetime) {
        // Intro ripple spawned at t = 0, aged by the current local clock.
        info.valid = true;
        info.x = 0.0;
        info.y = 0.0;
        info.age = time;
        info.strength = 1.1;
    } else if (clickEvent && clickRipple > 0.5) {
        info.valid = true;
        let p = to_plane_norm(u.event.xy, view, tiltDeg);
        info.x = p.x;
        info.y = p.y;
        info.age = 0.0;
        info.strength = 1.2 * max(u.event.z, 0.0);
    } else if (autoRipple > 0.5 && time >= info.next_auto) {
        info.valid = true;
        info.x = 0.0;
        info.y = 0.0;
        info.age = 0.0;
        info.strength = 1.0;
        info.next_auto = time + rippleInterval;
    } else if (u.params[4].w > 0.5 && u.pointer_smooth.w > 0.5) {
        // Drag/travel ripples: accumulate pointer travel in plane units and
        // spawn at cellSize * 1.6, as in the original pointermove handler.
        let p = to_plane_norm(u.pointer_smooth.xy, view, tiltDeg);
        if (info.prev_x != 0.0 || info.prev_y != 0.0) {
            let prevPlane = to_plane_norm(vec2<f32>(info.prev_x, info.prev_y), view, tiltDeg);
            let step = distance(p, prevPlane);
            if (step < cellSize * 6.0) {
                info.travel += step;
                if (info.travel > cellSize * 1.6) {
                    info.travel = 0.0;
                    info.valid = true;
                    info.x = p.x;
                    info.y = p.y;
                    info.age = 0.0;
                    info.strength = 0.32;
                }
            }
        }
        info.prev_x = u.pointer_smooth.x;
        info.prev_y = u.pointer_smooth.y;
    }
    info.slot = best_slot;
    return info;
}

@fragment
fn fs_sim(in: SimOut) -> @location(0) vec4<f32> {
    let slot = i32(u32(in.pos.x));
    let dt = u.timing.y;
    let rippleSpeed = u.params[2].y;
    let lifetime = 9.0 / max(0.2, rippleSpeed);
    let spawn = compute_spawn();
    if (slot == CONTROL_TEXEL) {
        return vec4<f32>(spawn.prev_x, spawn.prev_y, spawn.travel, spawn.next_auto);
    }
    if (spawn.valid && slot == spawn.slot) {
        return vec4<f32>(spawn.x, spawn.y, spawn.age, spawn.strength);
    }
    let prev = textureLoad(ripple_state_tex, vec2<i32>(slot, 0), 0);
    if (prev.w <= 0.0) { return vec4<f32>(0.0); }
    let age = prev.z + dt;
    if (age >= lifetime) { return vec4<f32>(0.0); }
    return vec4<f32>(prev.x, prev.y, age, prev.w);
}

@fragment
fn fs_main(in: VSOut) -> @location(0) vec4<f32> {
    let variant = i32(round(u.params[1].x));
    let cellSize = u.params[1].y;
    let lineWidth = u.params[1].z;
    let glowAmt = u.params[1].w;
    let rippleStrength = u.params[2].x;
    let rippleSpeed = u.params[2].y;
    let rippleSize = u.params[2].z;
    let tiltDeg = u.params[3].y;
    let rotationDeg = u.params[3].z;
    let fade = u.params[3].w;
    let opacity = u.params[4].x;
    let lightMode = u.params[4].y;
    let intro = u.params[4].z;
    let mouseInteraction = u.params[4].w;

    let res = u.resolution;
    let view = u.rect_size;
    let ratio = res.x / max(view.x, 1.0);
    let frag = vec2<f32>(in.pos.x, res.y - in.pos.y);
    let css = frag / ratio;
    let screen = vec2<f32>(css.x - view.x * 0.5, view.y * 0.5 - css.y);
    var plane = screen;
    let tilt = tiltDeg * PI / 180.0;
    let focal = view.y * 1.15;
    var horizon = 1.0;
    if (tilt > 0.0001) {
        let depth = focal + screen.y * tan(tilt);
        horizon = smoothstep(0.0, focal * 0.35, depth);
        let scale = focal / max(depth, 0.001);
        plane = vec2<f32>(screen.x * scale, screen.y * scale / cos(tilt));
    }

    let waveLength = cellSize * 2.4 * rippleSize;
    let waveSpeed = 240.0 * rippleSpeed;
    let lifetime = 9.0 / max(0.2, rippleSpeed);

    var push = vec2<f32>(0.0);
    var lift = 0.0;
    for (var i = 0; i < MAX_RIPPLES; i = i + 1) {
        let r = textureLoad(ripple_state_tex, vec2<i32>(i, 0), 0);
        if (r.w <= 0.0 || r.z >= lifetime) { continue; }
        let delta = plane - r.xy;
        let dist = length(delta);
        let x = (dist - r.z * waveSpeed) / waveLength;
        let packet = exp(-x * x * 1.8);
        let spread = 1.0 / (1.0 + dist / (waveLength * 5.0));
        let calm = smoothstep(0.0, waveLength * 0.9, dist);
        let wave = sin(x * 6.28318) * packet * spread * calm * r.w * exp(-r.z * 0.55);
        push += select(vec2<f32>(0.0), delta / dist, dist > 0.001) * wave;
        lift += wave;
    }

    let bent = plane + push * rippleStrength * cellSize * 0.22;
    let rot = rotationDeg * PI / 180.0;
    let turn = mat2x2<f32>(vec2<f32>(cos(rot), sin(rot)), vec2<f32>(-sin(rot), cos(rot)));
    let grid = (turn * bent) / cellSize;
    let fw = max(vec2<f32>(fwidth(grid.x), fwidth(grid.y)), vec2<f32>(0.00001));
    let offset = abs(fract(grid - vec2<f32>(0.5)) - vec2<f32>(0.5));
    let dist = offset / fw;
    let width = max(lineWidth * ratio, 1.0);
    let thin = min(lineWidth * ratio, 1.0);
    var shape = 0.0;
    var edge = min(dist.x, dist.y);
    if (variant == 1) {
        edge = length(dist);
        shape = (1.0 - smoothstep(width * 1.7 - 0.5, width * 1.7 + 0.5, edge)) * thin * 1.8;
    } else if (variant == 2) {
        let arm = 0.16;
        let cover = (vec2<f32>(1.0) - vec2<f32>(smoothstep(width * 0.5 - 0.5, width * 0.5 + 0.5, dist.x),
                                               smoothstep(width * 0.5 - 0.5, width * 0.5 + 0.5, dist.y))) * thin;
        let reach = vec2<f32>(1.0) - vec2<f32>(smoothstep(arm - fw.x * 0.5, arm + fw.x * 0.5, offset.x),
                                               smoothstep(arm - fw.y * 0.5, arm + fw.y * 0.5, offset.y));
        shape = max(cover.x * reach.y, cover.y * reach.x);
        let clamped = max(offset - vec2<f32>(arm), vec2<f32>(0.0)) / fw;
        edge = max(min(dist.x, dist.y), length(clamped));
    } else {
        let cover = (vec2<f32>(1.0) - vec2<f32>(smoothstep(width * 0.5 - 0.5, width * 0.5 + 0.5, dist.x),
                                               smoothstep(width * 0.5 - 0.5, width * 0.5 + 0.5, dist.y))) * thin;
        shape = max(cover.x, cover.y);
    }
    let halo = exp(-edge / (ratio * 2.4)) * glowAmt;
    let far = 1.0 - smoothstep(0.18, 0.5, max(fw.x, fw.y));

    var pointerPlane = vec2<f32>(0.0);
    var pointerPresence = 0.0;
    if (mouseInteraction > 0.5) {
        let px = u.pointer_smooth.x * view.x;
        let py = u.pointer_smooth.y * view.y;
        let sx = px - view.x * 0.5;
        let sy = view.y * 0.5 - py;
        if (tilt > 0.0001) {
            let depth = focal + sy * tan(tilt);
            if (depth > focal * 0.05) {
                let scale = focal / depth;
                pointerPlane = vec2<f32>(sx * scale, (sy * scale) / cos(tilt));
            }
        } else {
            pointerPlane = vec2<f32>(sx, sy);
        }
        pointerPresence = u.pointer_smooth.z;
    }
    let toPointer = (plane - pointerPlane) / (cellSize * 3.2);
    let near = pointerPresence * exp(-dot(toPointer, toPointer));
    // The original multiplies shine by the summed ripple lift; recover it
    // from push? Keep an explicit lift accumulator.
    let shine = max(1.0 + lift * 3.4 * rippleStrength, 0.25) * (1.0 + near * 1.6);

    let radius = length(plane);
    let introRaw = select(1.0, u.timing.z, intro > 0.5);
    let presenceRaw = introRaw * introRaw * (3.0 - 2.0 * introRaw);
    let presence = min(1.0, presenceRaw * 1.6);
    let diagonal = length(view);
    let revealLimit = select(1.0e6, presence * diagonal * 1.4 + cellSize * 4.0, intro > 0.5);
    let reveal = 1.0 - smoothstep(revealLimit - cellSize * 4.0, revealLimit, radius);
    let uv = frag / res;
    let edgeFade = fade * 0.5;
    var mask = smootherstep(edgeFade, uv.x) * smootherstep(edgeFade, 1.0 - uv.x)
        * smootherstep(edgeFade, uv.y) * smootherstep(edgeFade, 1.0 - uv.y);
    mask *= horizon * far * reveal * presence * opacity;

    let level = (shape * 0.26 + halo * 0.1) * shine * mask;
    let dither = (hash21(frag) - 0.5) / 255.0;
    let color = u.params[0].rgb;
    if (lightMode > 0.5) {
        let tint = pow(color, vec3<f32>(2.2));
        let tone = 0.2126 * tint.r + 0.7152 * tint.g + 0.0722 * tint.b;
        let depth = min(1.0, 0.12 / max(tone, 0.001));
        let ink = pow(min(vec3<f32>(1.0), tint * depth), vec3<f32>(1.0 / 2.2));
        let alpha = clamp(level * 1.2 + dither, 0.0, 1.0);
        return vec4<f32>(ink * alpha, alpha);
    }
    let alpha = clamp(level + dither, 0.0, 1.0);
    let outColor = mix(color, vec3<f32>(1.0), clamp(level - 0.7, 0.0, 1.0));
    return vec4<f32>(outColor * alpha, alpha);
}
