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

// BamboUI shader surface · Orb (1:1 WGSL port of React Bits Orb).
// Source: https://github.com/DavidHDev/react-bits/blob/main/src/content/Backgrounds/Orb/Orb.jsx
// License: MIT + Commons Clause License Condition v1.0, Copyright (c) 2026 David Haz.
// Same snoise3, light1/light2, draw(), toPlane(), tilt and premultiplied output.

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
@group(0) @binding(3) var orb_state_tex: texture_2d<f32>;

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

// React Bits Orb pointer.toOrb inverse mapping (tilt + rotation).
fn to_orb_pointer(pulse: f32, rotation: f32) -> vec2<f32> {
    let view = u.rect_size;
    let sizeP = u.params[4].x;
    let side = min(view.x, view.y);
    let scale = 1.0 / (sizeP * (1.0 + pulse));
    let lx = u.pointer_smooth.x * view.x;
    let ly = u.pointer_smooth.y * view.y;
    var ux = ((lx - view.x * 0.5) / side) * 2.0 * scale;
    var uy = ((view.y * 0.5 - ly) / side) * 2.0 * scale;
    let tiltX = -u.params[5].z * PI / 180.0;
    let tiltY = u.params[5].w * PI / 180.0;
    if (abs(tiltX) + abs(tiltY) > 0.0001) {
        let cx = cos(tiltX);
        let sx = sin(tiltX);
        let cy = cos(tiltY);
        let sy = sin(tiltY);
        let normal = vec3<f32>(sy * cx, -sx, cy * cx);
        let ray = vec3<f32>(ux, uy, -FOCAL);
        let denom = dot(normal, ray);
        let t = -(normal.z * FOCAL) / select(-0.00001, denom, abs(denom) > 0.00001);
        if (t <= 0.0) { return vec2<f32>(99.0, 99.0); }
        let q = vec3<f32>(ray.x * t, ray.y * t, FOCAL + ray.z * t);
        ux = q.x * cy - q.z * sy;
        uy = q.x * sy * sx + q.y * cx + q.z * cy * sx;
    }
    let sr = sin(rotation);
    let cr = cos(rotation);
    return vec2<f32>(cr * ux - sr * uy, sr * ux + cr * uy);
}

// 2x1 state:
//   texel 0: pulse, pulseSpeed, echo, kick
//   texel 1: swirl, orbit, rotation, hover
// Reproduces React Bits Orb's per-frame state: click adds pulseSpeed += 0.9,
// kick = 2.2 and resets echo = 0; pulse spring -170/-11; echo refills in
// 1.2 s; hover eases 0.16 s; orbit follows pointer or drifts; rotation grows
// 0.3 * hover while rotateOnHover is enabled.
@fragment
fn fs_sim(in: SimOut) -> @location(0) vec4<f32> {
    let prev0 = textureLoad(orb_state_tex, vec2<i32>(0, 0), 0);
    let prev1 = textureLoad(orb_state_tex, vec2<i32>(1, 0), 0);
    let slot = i32(u32(in.pos.x));
    let dt = u.timing.y;
    let speed = u.params[6].x;
    let hoverIntensity = u.params[6].z;
    let forceHover = u.params[7].x;
    let rotateOnHover = u.params[7].y;
    let followCursor = u.params[7].z;
    let intro = u.params[7].w;
    let clickPulse = u.params[8].z;
    let fresh = prev0.x == 0.0 && prev0.y == 0.0 && prev0.z == 0.0 && prev0.w == 0.0 &&
                prev1.x == 0.0 && prev1.y == 0.0 && prev1.z == 0.0 && prev1.w == 0.0;
    var pulse = prev0.x;
    var pulseSpeed = prev0.y;
    var echo = prev0.z;
    var kick = prev0.w;
    var swirl = prev1.x;
    var orbit = prev1.y;
    var rotation = prev1.z;
    var hover = prev1.w;
    if (fresh) {
        echo = 1.0;
        kick = select(0.0, 2.5, intro > 0.5);
    }
    // Hover zone / aimed computed from the current pointer state.
    var zone = 0.0;
    var aimed = 0.0;
    var px = 0.0;
    var py = 0.0;
    var hasPtr = false;
    if (u.pointer_smooth.w > 0.5) {
        let p = to_orb_pointer(pulse, rotation);
        px = p.x;
        py = p.y;
        hasPtr = true;
        let dist = length(vec2<f32>(px, py));
        let region = clamp((1.45 - dist) / 0.4, 0.0, 1.0);
        zone = region * region * (3.0 - 2.0 * region);
        aimed = zone * clamp((dist - 0.15) / 0.45, 0.0, 1.0);
    }
    let click = select(0.0, u.event.z, u.event.w > 0.5 && u.event.w < 1.5 && clickPulse > 0.5);
    if (click > 0.0) {
        pulseSpeed += 0.9 * click;
        kick = 2.2;
        echo = 0.0;
    }
    let step = dt * speed;
    swirl += step * 2.0 * (1.0 + kick);
    echo = min(1.0, echo + dt / 1.2);
    let targetHover = select(zone, 1.0, forceHover > 0.5);
    if (dt > 0.0) {
        hover += (targetHover - hover) * (1.0 - exp(-dt / 0.16));
        if (rotateOnHover > 0.5) { rotation += dt * 0.3 * hover; }
        let nearZone = zone > 0.5;
        if (followCursor > 0.5 && nearZone && hasPtr) {
            let aim = atan2(py, px);
            let delta = atan2(sin(aim - orbit), cos(aim - orbit));
            orbit += delta * (1.0 - exp(-dt * 6.0));
        } else {
            orbit -= step;
        }
        orbit = atan2(sin(orbit), cos(orbit));
    }
    pulseSpeed += (-170.0 * pulse - 11.0 * pulseSpeed) * dt;
    pulse += pulseSpeed * dt;
    kick *= exp(-dt * 2.5);
    if (slot == 0) {
        return vec4<f32>(pulse, pulseSpeed, echo, kick);
    }
    return vec4<f32>(swirl, orbit, rotation, hover);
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

const INTRO_SECONDS: f32 = 1.1;
const FOCAL: f32 = 3.2;
const PI: f32 = 3.141592653589793;

fn sstep_rev(a: f32, b: f32, x: f32) -> f32 {
    return 1.0 - smoothstep(b, a, x);
}

fn hash33(p3_in: vec3<f32>) -> vec3<f32> {
    var p3 = fract(p3_in * vec3<f32>(0.1031, 0.11369, 0.13787));
    p3 += vec3<f32>(dot(p3, p3.yxz + vec3<f32>(19.19)));
    return -1.0 + 2.0 * fract(vec3<f32>(p3.x + p3.y, p3.x + p3.z, p3.y + p3.z) * p3.zyx);
}

fn snoise3(p: vec3<f32>) -> f32 {
    let K1 = 0.333333333;
    let K2 = 0.166666667;
    let i = floor(p + vec3<f32>((p.x + p.y + p.z) * K1));
    let d0 = p - (i - vec3<f32>((i.x + i.y + i.z) * K2));
    let e = step(vec3<f32>(0.0), d0 - d0.yzx);
    let i1 = e * (vec3<f32>(1.0) - e.zxy);
    let i2 = vec3<f32>(1.0) - e.zxy * (vec3<f32>(1.0) - e);
    let d1 = d0 - (i1 - vec3<f32>(K2));
    let d2 = d0 - (i2 - vec3<f32>(K1));
    let d3 = d0 - vec3<f32>(0.5);
    let h = max(vec4<f32>(0.6) - vec4<f32>(dot(d0, d0), dot(d1, d1), dot(d2, d2), dot(d3, d3)), vec4<f32>(0.0));
    let n = h * h * h * h * vec4<f32>(
        dot(d0, hash33(i)),
        dot(d1, hash33(i + i1)),
        dot(d2, hash33(i + i2)),
        dot(d3, hash33(i + vec3<f32>(1.0))));
    return dot(vec4<f32>(31.316), n);
}

fn light1(intensity: f32, attenuation: f32, dist: f32) -> f32 {
    return intensity / (1.0 + dist * attenuation);
}
fn light2(intensity: f32, attenuation: f32, dist: f32) -> f32 {
    return intensity / (1.0 + dist * dist * attenuation);
}

fn hue_shift(rgb: vec3<f32>, degrees: f32) -> vec3<f32> {
    if (abs(degrees) < 0.001) { return rgb; }
    let angle = degrees * PI / 180.0;
    let c = cos(angle);
    let s = sin(angle);
    let y = 0.299 * rgb.r + 0.587 * rgb.g + 0.114 * rgb.b;
    let i = 0.596 * rgb.r - 0.274 * rgb.g - 0.322 * rgb.b;
    let q = 0.211 * rgb.r - 0.523 * rgb.g + 0.312 * rgb.b;
    let ni = i * c - q * s;
    let nq = i * s + q * c;
    return vec3<f32>(y + 0.956 * ni + 0.621 * nq,
                     y - 0.272 * ni - 0.647 * nq,
                     y - 1.106 * ni + 1.703 * nq);
}

struct OrbState {
    time: f32,
    rotation: f32,
    reach: vec2<f32>,
    near: f32,
    awake: f32,
    orbit: f32,
    echo: vec2<f32>,
    swirl: f32,
    reveal: f32,
    pulse: f32,
    kick: f32,
};

var<private> st: OrbState;

fn draw(uv_in: vec2<f32>) -> vec4<f32> {
    let bg = u.params[3].rgb;
    let c1 = hue_shift(u.params[0].rgb, u.params[6].y);
    let c2 = hue_shift(u.params[1].rgb, u.params[6].y);
    let c3 = hue_shift(u.params[2].rgb, u.params[6].y);
    let glow = u.params[4].y;
    let bleed = u.params[4].z;
    let wobble = u.params[4].w;
    let highlight = u.params[5].x;
    let trailAmt = u.params[5].y;

    var uv = uv_in;
    let rawLen = length(uv);
    var dir = select(vec2<f32>(1.0, 0.0), uv / rawLen, rawLen > 0.0001);
    let reachAmount = length(st.reach);
    let reachDir = select(vec2<f32>(1.0, 0.0), st.reach / reachAmount, reachAmount > 0.00001);
    let facing = exp((dot(dir, reachDir) - 1.0) * 3.2);
    let len = max(rawLen - reachAmount * facing * smoothstep(0.25, 0.65, rawLen), 0.0);
    uv = dir * len;
    let ang = atan2(dir.y, dir.x);
    let invLen = select(0.0, 1.0 / max(len, 0.00001), len > 0.0);
    let near = facing * st.near;
    let bgLuminance = dot(bg, vec3<f32>(0.299, 0.587, 0.114));

    let n0 = snoise3(vec3<f32>(uv * 0.65, st.time * 0.5)) * 0.5 + 0.5;
    let r0 = mix(0.8 - 0.04 * wobble, 0.8 + 0.04 * wobble, n0);
    let d0 = distance(uv, (r0 * invLen) * uv);
    var v0 = light1(1.0, 10.0 / max(glow, 0.0001), d0);
    v0 *= sstep_rev(r0 * 1.05, r0, len);
    let reach = max(bleed, 0.04);
    let innerFade = smoothstep(r0 * (1.0 - 0.2 * reach), r0 * (1.0 - 0.05 * reach), len);
    v0 *= mix(innerFade, 1.0, bgLuminance * 0.7 * min(bleed, 1.0));
    let body = smoothstep(0.8 - 0.2 * reach, 0.8, len);
    let cl = cos(ang + st.swirl) * 0.5 + 0.5;

    let pos = vec2<f32>(cos(st.orbit), sin(st.orbit)) * r0;
    let d = distance(uv, pos);
    let head = vec2<f32>(cos(st.orbit), sin(st.orbit));
    let lag = atan2(head.x * dir.y - head.y * dir.x, dot(dir, head));
    let trail = select(0.0, smoothstep(0.0, 0.35, lag) * exp(-max(lag, 0.0) * 2.6 / max(trailAmt, 0.0001)), trailAmt > 0.0);
    var v1 = (light2(1.5, 5.0, d) + trail * 0.6) * highlight;
    v1 *= light1(1.0, 50.0, d0);
    let band = v0 * sstep_rev(1.0, mix(0.6, 1.0, n0 * 0.5), len) * body;
    let heat = pow(clamp(band / 0.82, 0.0, 1.0), 3.0);
    let bloom = light2(1.0, 160.0 / max(glow, 0.0001), max(len - r0, 0.0))
        * sstep_rev(0.4, 0.0, len - r0) * step(r0, len);

    let v2 = sstep_rev(1.0, mix(0.6, 1.0, n0 * 0.5), len);
    let v3 = body;

    let colBase = mix(c1, c2, cl);
    let fadeAmount = mix(1.0, 0.1, bgLuminance);

    let echoD = abs(len - r0 - st.echo.x);
    let echo = light1(1.0, 60.0, echoD) * sstep_rev(0.12, 0.0, echoD) * st.echo.y;

    var darkCol = mix(c3, colBase, v0);
    darkCol = (darkCol + vec3<f32>(v1)) * v2 * v3 * (1.0 + st.awake + near * 0.35)
        + mix(colBase, vec3<f32>(1.0), 0.25) * heat * (0.28 + near * 0.3);
    darkCol = clamp(darkCol + colBase * (bloom * 0.1 + echo), vec3<f32>(0.0), vec3<f32>(1.0));

    var lightCol = (colBase + vec3<f32>(v1)) * mix(1.0, v2 * v3, fadeAmount);
    lightCol = mix(bg, lightCol, clamp(v0 + echo, 0.0, 1.0));
    lightCol = mix(lightCol, colBase, clamp(v0, 0.0, 1.0) * clamp(near * 0.4 + st.awake, 0.0, 0.6));
    lightCol = clamp(mix(lightCol, vec3<f32>(1.0), clamp(v1 * 0.35, 0.0, 0.6)), vec3<f32>(0.0), vec3<f32>(1.0));

    let finalCol = mix(darkCol, lightCol, bgLuminance);
    let alpha = max(max(finalCol.r, finalCol.g), finalCol.b);
    return vec4<f32>(finalCol / (alpha + 1e-5), alpha);
}

fn to_plane(p_in: vec2<f32>, tiltXRad: f32, tiltYRad: f32) -> vec2<f32> {
    let cx = cos(tiltXRad);
    let sx = sin(tiltXRad);
    let cy = cos(tiltYRad);
    let sy = sin(tiltYRad);
    let ex = vec3<f32>(cy, 0.0, -sy);
    let ey = vec3<f32>(sy * sx, cx, cy * sx);
    let normal = vec3<f32>(sy * cx, -sx, cy * cx);
    let origin = vec3<f32>(0.0, 0.0, FOCAL);
    let ray = vec3<f32>(p_in, -FOCAL);
    let denom = dot(normal, ray);
    let t = -dot(normal, origin) / select(-0.00001, denom, abs(denom) > 0.00001);
    let q = origin + ray * t;
    // Hit flag folds into scale: miss -> huge coords far outside the orb.
    let hitScale = select(100.0, 1.0, t > 0.0);
    return vec2<f32>(dot(q, ex), dot(q, ey)) * hitScale;
}

@fragment
fn fs_main(in: VSOut) -> @location(0) vec4<f32> {
    let sizeP = u.params[4].x;
    let hoverIntensity = u.params[6].z;
    let opacity = u.params[6].w;
    let forceHover = u.params[7].x;
    let rotateOnHover = u.params[7].y;
    let intro = u.params[7].w;

    let res = u.resolution;
    // Original gl_FragCoord bottom-left.
    let frag = vec2<f32>(in.pos.x, res.y - in.pos.y);

    let sim0 = textureLoad(orb_state_tex, vec2<i32>(0, 0), 0);
    let sim1 = textureLoad(orb_state_tex, vec2<i32>(1, 0), 0);
    let pulse = sim0.x;
    let echoVal = sim0.z;
    let swirl = sim1.x;
    let orbit = sim1.y;
    let rotation = sim1.z;

    let introRaw = select(1.0, u.timing.z, intro > 0.5);
    st.reveal = introRaw;
    let back = st.reveal - 1.0;
    let grow = 1.0 + 2.2 * back * back * back + 1.2 * back * back;
    st.time = u.time * u.params[6].x;
    st.swirl = swirl;
    st.orbit = orbit;
    st.rotation = rotation;
    st.pulse = pulse;
    st.echo = vec2<f32>(echoVal * 0.55, select(0.0, (1.0 - echoVal) * (1.0 - echoVal), echoVal < 1.0));
    st.kick = sim0.w;

    // Pointer mapped to orb coordinates (toOrb inverse) to derive hover zone.
    var zone = 0.0;
    var aimed = 0.0;
    var px = 0.0;
    var py = 0.0;
    if (u.pointer_smooth.w > 0.5) {
        let side = min(u.rect_size.x, u.rect_size.y);
        let lx = u.pointer_smooth.x * u.rect_size.x;
        let ly = u.pointer_smooth.y * u.rect_size.y;
        let scale = 1.0 / (sizeP * (1.0 + st.pulse));
        var ux = ((lx - u.rect_size.x / 2.0) / side) * 2.0 * scale;
        var uy = ((u.rect_size.y / 2.0 - ly) / side) * 2.0 * scale;
        px = ux; py = uy;
        let dist = length(vec2<f32>(px, py));
        let region = clamp((1.45 - dist) / 0.4, 0.0, 1.0);
        zone = region * region * (3.0 - 2.0 * region);
        aimed = zone * clamp((dist - 0.15) / 0.45, 0.0, 1.0);
    }
    let hover = select(zone, 1.0, forceHover > 0.5);
    st.awake = hover * hoverIntensity * 0.18;
    st.near = aimed * hoverIntensity;
    let reachLen = 0.075 * hoverIntensity * aimed;
    let pd = length(vec2<f32>(px, py));
    st.reach = select(vec2<f32>(0.0), vec2<f32>(px, py) / max(pd, 0.0001) * reachLen, pd > 0.0001);

    let tiltXRad = -u.params[5].z * PI / 180.0;
    let tiltYRad = u.params[5].w * PI / 180.0;

    var uv = (frag - res * 0.5) / min(res.x, res.y) * 2.0;
    let uScale = 1.0 / (sizeP * (1.0 + st.pulse) * (0.62 + 0.38 * grow));
    uv *= uScale;
    if (abs(tiltXRad) + abs(tiltYRad) > 0.0001) {
        uv = to_plane(uv, tiltXRad, tiltYRad);
    }
    let sr = sin(st.rotation);
    let cr = cos(st.rotation);
    uv = vec2<f32>(cr * uv.x - sr * uv.y, sr * uv.x + cr * uv.y);

    let col = draw(uv);
    let dither = (fract(sin(dot(frag, vec2<f32>(12.9898, 78.233))) * 43758.5453) - 0.5) / 255.0;
    let reveal = min(1.0, st.reveal / 0.55);
    let revealEased = reveal * reveal * (3.0 - 2.0 * reveal);
    let alpha = clamp(col.a * revealEased * opacity + dither, 0.0, 1.0);
    return vec4<f32>(col.rgb * alpha * alpha, alpha);
}
