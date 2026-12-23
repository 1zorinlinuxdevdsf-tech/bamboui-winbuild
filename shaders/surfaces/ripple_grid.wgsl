// BamboUI shader surface · RippleGrid (1:1 WGSL port of React Bits RippleGrid).
// Source: https://github.com/DavidHDev/react-bits/blob/main/src/content/Backgrounds/RippleGrid/RippleGrid.jsx
// License: MIT + Commons Clause License Condition v1.0, Copyright (c) 2026 David Haz.
// The CPU spawns center auto-ripples every rippleInterval (0.4s + k*interval)
// plus an intro ripple at t=0; the shader reproduces that schedule analytically
// and evaluates the same grid/ripple SDF. Click/travel ripples are not stored
// by the stateless surface contract (documented limitation).

struct SurfaceUniforms {
    resolution: vec2<f32>,
    rect_size: vec2<f32>,
    time: f32,
    scale: f32,
    pointer: vec2<f32>,
    colors: array<vec4<f32>, 4>,
    params: array<vec4<f32>, 16>,
    pointer_smooth: vec4<f32>,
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

const MAX_RIPPLES: i32 = 12;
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

@fragment
fn fs_main(in: VSOut) -> @location(0) vec4<f32> {
    let variant = i32(round(u.params[1].x));
    let cellSize = u.params[1].y;
    let lineWidth = u.params[1].z;
    let glowAmt = u.params[1].w;
    let rippleStrength = u.params[2].x;
    let rippleSpeed = u.params[2].y;
    let rippleSize = u.params[2].z;
    let autoRipple = u.params[2].w;
    let rippleInterval = max(u.params[3].x, 0.3);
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
    let time = u.time;

    var ripples: array<vec4<f32>, 12>;
    var rippleCount = 0;
    if (intro > 0.5 && time < lifetime) {
        ripples[0] = vec4<f32>(0.0, 0.0, time, 1.1 * exp(-time * 0.55));
        rippleCount = 1;
    } else {
        ripples[0] = vec4<f32>(0.0);
    }
    if (autoRipple > 0.5 && rippleCount < MAX_RIPPLES) {
        let latest = i32(floor((time - 0.4) / rippleInterval));
        for (var j = 0; j < 12; j = j + 1) {
            if (j > 10 || rippleCount >= MAX_RIPPLES) { break; }
            let k = latest - j;
            if (k < 0) { break; }
            let birth = 0.4 + f32(k) * rippleInterval;
            let age = time - birth;
            if (age < 0.0 || age >= lifetime) { continue; }
            ripples[rippleCount] = vec4<f32>(0.0, 0.0, age, exp(-age * 0.55));
            rippleCount = rippleCount + 1;
        }
    }

    var push = vec2<f32>(0.0);
    var lift = 0.0;
    for (var i = 0; i < MAX_RIPPLES; i = i + 1) {
        if (i >= rippleCount) { break; }
        let ripple = ripples[i];
        let delta = plane - ripple.xy;
        let dist = length(delta);
        let x = (dist - ripple.z * waveSpeed) / waveLength;
        let packet = exp(-x * x * 1.8);
        let spread = 1.0 / (1.0 + dist / (waveLength * 5.0));
        let calm = smoothstep(0.0, waveLength * 0.9, dist);
        let wave = sin(x * 6.28318) * packet * spread * calm * ripple.w;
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
        let sy = py - view.y * 0.5;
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
    let shine = max(1.0 + lift * 3.4 * rippleStrength, 0.25) * (1.0 + near * 1.6);

    let radius = length(plane);
    let introRaw = select(1.0, clamp(time / INTRO_SECONDS, 0.0, 1.0), intro > 0.5);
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
