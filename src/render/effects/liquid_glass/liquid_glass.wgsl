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

// BamboUI · liquid glass
// Port of the single-lens path of bilalgursen/liquid-glass (MIT), FRAGMENT in
// src/components/liquid-glass/engine.ts: same design units (the glass is 120
// units tall), same height field, normal, refraction, top reflection, tint
// cover, inner shading, rim light, fresnel, rim mirror of the surroundings,
// caustic and drop shadow. What the original reads from canvases (the page
// behind the glass, the picture around it) is BamboUI's backdrop copy.
// Not ported (no single-lens equivalent): cohesion between lenses, droplets,
// blobs, the radial / bezel bends, pointer light and press glow.

struct Globals {
    resolution: vec2<f32>,
    _pad: vec2<f32>,
};

@group(0) @binding(0) var<uniform> globals: Globals;

struct CompositeParams {
    rect: vec4<f32>,
    mask: vec4<f32>,
    uv: vec4<f32>,
    rad: vec4<f32>,
    shape: vec4<f32>,
};

@group(1) @binding(0) var<uniform> composite: CompositeParams;
@group(1) @binding(1) var back_tex: texture_2d<f32>;
@group(1) @binding(2) var back_sampler: sampler;

struct Params {
    a0: vec4<f32>,  // uSize (source texture, device px), uCenter (design)
    a1: vec4<f32>,  // uHalf, uLightDir
    a2: vec4<f32>,  // uUnit (device px / design), uDevicePx, uRadius, uBevel
    a3: vec4<f32>,  // uBodyX, uBand, uFieldRadius, uCssPx
    a4: vec4<f32>,  // uCorners
    a5: vec4<f32>,  // uFieldCorners
    a6: vec4<f32>,  // uRim, uCaustic, uInner, uTopRefl
    a7: vec4<f32>,  // uTopBase, uRimWidth, uFresnel, uShadow
    a8: vec4<f32>,  // uShadowSoft, uShadowOffset, uShadowFlush, uLightMix
    a9: vec4<f32>,  // uEdgeClear, uTextured, uRefract, uMag
    a10: vec4<f32>, // uDisp, uBlurCenter, uBlurEdge, uBlurShift
    a11: vec4<f32>, // uFrost, uFrostBlur, uFrostMix, uFrostEdge
    a12: vec4<f32>, // uSaturation, uBendCurve, uEdgeBand, uReach
    a13: vec4<f32>, // uMirror
    a14: vec4<f32>, // uSeen
    a15: vec4<f32>, // uBounce.xy, uFall, uSoft
    a16: vec4<f32>, // uUnder.xy, crop size (device px)
    a17: vec4<f32>, // tint colour rgb, auto (1 = white/black from the page)
    a18: vec4<f32>, // crop origin (logical px), scale, unused
    a19: vec4<f32>, // quad size (device px), mask top / bottom (node)
    a20: vec4<f32>, // uSurface (nearest painted ancestor), unused
};

@group(2) @binding(0) var<uniform> P: Params;

const QUAD: array<vec2<f32>, 6> = array<vec2<f32>, 6>(
    vec2<f32>(0.0, 0.0), vec2<f32>(1.0, 0.0), vec2<f32>(0.0, 1.0),
    vec2<f32>(1.0, 0.0), vec2<f32>(1.0, 1.0), vec2<f32>(0.0, 1.0),
);

struct VOut {
    @builtin(position) pos: vec4<f32>,
    // Device px in the source texture (top-left origin).
    @location(0) dev: vec2<f32>,
    // Device px inside the quad (for the canvas-edge fade of the shadow).
    @location(1) qpos: vec2<f32>,
};

@vertex
fn vs_glass(@builtin(vertex_index) vid: u32) -> VOut {
    let q = QUAD[vid];
    let p = composite.rect.xy + q * composite.rect.zw;
    var out: VOut;
    out.pos = vec4<f32>(p.x / globals.resolution.x * 2.0 - 1.0,
                       1.0 - p.y / globals.resolution.y * 2.0, 0.0, 1.0);
    out.dev = (p - P.a18.xy) * P.a18.z;
    out.qpos = q * P.a19.xy;
    return out;
}

// ── uniforms by their original names ─────────────────────────────────────
fn uSize() -> vec2<f32> { return P.a0.xy; }
fn uCenter() -> vec2<f32> { return P.a0.zw; }
fn uHalf() -> vec2<f32> { return P.a1.xy; }
fn uLightDir() -> vec2<f32> { return P.a1.zw; }
fn uUnit() -> f32 { return P.a2.x; }
fn uDevicePx() -> f32 { return P.a2.y; }
fn uBevel() -> f32 { return P.a2.w; }
fn uBodyX() -> f32 { return P.a3.x; }
fn uBand() -> f32 { return P.a3.y; }
fn uCorners() -> vec4<f32> { return P.a4; }
fn uFieldCorners() -> vec4<f32> { return P.a5; }

// design units -> texture uv (top row at v = 0 here: no flip needed)
fn toUv(d: vec2<f32>) -> vec2<f32> {
    let q = d * uUnit();
    let hi = (P.a16.zw - vec2<f32>(0.5)) / uSize();
    return clamp(q / uSize(), vec2<f32>(0.5) / uSize(), hi);
}

// textureLod: the backdrop service builds a real mip chain of the copied
// region, so this is the reference's read exactly (trilinear). The uv is kept
// half a texel of the level inside the region: past it lies another frame.
fn texLod(st: vec2<f32>, lod: f32) -> vec3<f32> {
    let l = clamp(lod, 0.0, 11.0);
    let margin = vec2<f32>(0.5 * exp2(l)) / uSize();
    let lo = margin;
    let hi = max(P.a16.zw / uSize() - margin, lo);
    return textureSampleLevel(back_tex, back_sampler, clamp(st, lo, hi), l).rgb;
}

fn backdrop(st: vec2<f32>, lod: f32) -> vec3<f32> {
    return texLod(st, max(lod, 0.0));
}

// What surrounds the glass, at a point in design units, blurred over spread.
fn around(d: vec2<f32>, spread: f32) -> vec3<f32> {
    return texLod(toUv(d), log2(max(spread * uUnit(), 1.0)));
}

fn frosted(p: vec2<f32>, sigma: f32) -> vec3<f32> {
    // Master kernel, kept intact: the same 32 golden-angle disk taps, Gaussian
    // weights and LOD. Only the constant geometry/weights are precomputed and
    // the loop unrolled (same samples, no quality reduction).
    let lod = max(log2(sigma * 0.8 * uUnit()) - 0.5, 0.0);
    let l = clamp(lod, 0.0, 11.0);
    let inv = 1.0 / uSize();
    let margin = vec2<f32>(0.5 * exp2(l)) * inv;
    let lo = margin;
    let hi = max(P.a16.zw * inv - margin, lo);
    let q = p * (uUnit() * inv);
    let step = sigma * (uUnit() * inv);
    var sum = vec3<f32>(0.0);
    sum += textureSampleLevel(back_tex, back_sampler, clamp(q + vec2<f32>(0.113242153, 0.291260132) * step, lo, hi), l).rgb * 0.9523448;
    sum += textureSampleLevel(back_tex, back_sampler, clamp(q + vec2<f32>(-0.485397941, -0.239494444) * step, lo, hi), l).rgb * 0.863739228;
    sum += textureSampleLevel(back_tex, back_sampler, clamp(q + vec2<f32>(0.670921434, -0.19530919) * step, lo, hi), l).rgb * 0.783377464;
    sum += textureSampleLevel(back_tex, back_sampler, clamp(q + vec2<f32>(-0.429255512, 0.706635306) * step, lo, hi), l).rgb * 0.710492509;
    sum += textureSampleLevel(back_tex, back_sampler, clamp(q + vec2<f32>(-0.182336451, -0.919597558) * step, lo, hi), l).rgb * 0.644388725;
    sum += textureSampleLevel(back_tex, back_sampler, clamp(q + vec2<f32>(0.835378682, 0.61348285) * step, lo, hi), l).rgb * 0.584435196;
    sum += textureSampleLevel(back_tex, back_sampler, clamp(q + vec2<f32>(-1.12014545, 0.121677511) * step, lo, hi), l).rgb * 0.530059707;
    sum += textureSampleLevel(back_tex, back_sampler, clamp(q + vec2<f32>(0.79893544, -0.909145705) * step, lo, hi), l).rgb * 0.480743279;
    sum += textureSampleLevel(back_tex, back_sampler, clamp(q + vec2<f32>(0.0266240818, 1.28819541) * step, lo, hi), l).rgb * 0.436015221;
    sum += textureSampleLevel(back_tex, back_sampler, clamp(q + vec2<f32>(-0.940681125, -0.985184131) * step, lo, hi), l).rgb * 0.395448635;
    sum += textureSampleLevel(back_tex, back_sampler, clamp(q + vec2<f32>(1.42885405, 0.0956939979) * step, lo, hi), l).rgb * 0.358656338;
    sum += textureSampleLevel(back_tex, back_sampler, clamp(q + vec2<f32>(-1.17027123, 0.936247298) * step, lo, hi), l).rgb * 0.325287174;
    sum += textureSampleLevel(back_tex, back_sampler, clamp(q + vec2<f32>(0.240308296, -1.54391003) * step, lo, hi), l).rgb * 0.295022656;
    sum += textureSampleLevel(back_tex, back_sampler, clamp(q + vec2<f32>(0.899662225, 1.35178646) * step, lo, hi), l).rgb * 0.267573931;
    sum += textureSampleLevel(back_tex, back_sampler, clamp(q + vec2<f32>(-1.63384751, -0.403204112) * step, lo, hi), l).rgb * 0.242679017;
    sum += textureSampleLevel(back_tex, back_sampler, clamp(q + vec2<f32>(1.52719441, -0.833679189) * step, lo, hi), l).rgb * 0.220100312;
    sum += textureSampleLevel(back_tex, back_sampler, clamp(q + vec2<f32>(-0.580839716, 1.69861163) * step, lo, hi), l).rgb * 0.199622315;
    sum += textureSampleLevel(back_tex, back_sampler, clamp(q + vec2<f32>(-0.740573002, -1.69396587) * step, lo, hi), l).rgb * 0.181049578;
    sum += textureSampleLevel(back_tex, back_sampler, clamp(q + vec2<f32>(1.73795732, 0.769925711) * step, lo, hi), l).rgb * 0.164204837;
    sum += textureSampleLevel(back_tex, back_sampler, clamp(q + vec2<f32>(-1.8496439, 0.622423656) * step, lo, hi), l).rgb * 0.14892732;
    sum += textureSampleLevel(back_tex, back_sampler, clamp(q + vec2<f32>(0.967316758, -1.75162911) * step, lo, hi), l).rgb * 0.135071214;
    sum += textureSampleLevel(back_tex, back_sampler, clamp(q + vec2<f32>(0.48126465, 1.99188431) * step, lo, hi), l).rgb * 0.122504272;
    sum += textureSampleLevel(back_tex, back_sampler, clamp(q + vec2<f32>(-1.73946212, -1.16995845) * step, lo, hi), l).rgb * 0.11110655;
    sum += textureSampleLevel(back_tex, back_sampler, clamp(q + vec2<f32>(2.11848495, -0.319163356) * step, lo, hi), l).rgb * 0.100769266;
    sum += textureSampleLevel(back_tex, back_sampler, clamp(q + vec2<f32>(-1.37486388, 1.7014422) * step, lo, hi), l).rgb * 0.0913937554;
    sum += textureSampleLevel(back_tex, back_sampler, clamp(q + vec2<f32>(-0.138264029, -2.22740921) * step, lo, hi), l).rgb * 0.0828905368;
    sum += textureSampleLevel(back_tex, back_sampler, clamp(q + vec2<f32>(1.63774286, 1.57910721) * step, lo, hi), l).rgb * 0.0751784525;
    sum += textureSampleLevel(back_tex, back_sampler, clamp(q + vec2<f32>(-2.31680602, -0.0591912807) * step, lo, hi), l).rgb * 0.0681838957;
    sum += textureSampleLevel(back_tex, back_sampler, clamp(q + vec2<f32>(1.77982766, -1.5487478) * step, lo, hi), l).rgb * 0.0618401082;
    sum += textureSampleLevel(back_tex, back_sampler, clamp(q + vec2<f32>(-0.270855767, 2.38502744) * step, lo, hi), l).rgb * 0.0560865427;
    sum += textureSampleLevel(back_tex, back_sampler, clamp(q + vec2<f32>(-1.43506397, -1.97423976) * step, lo, hi), l).rgb * 0.0508682855;
    sum += textureSampleLevel(back_tex, back_sampler, clamp(q + vec2<f32>(2.43064413, 0.494280165) * step, lo, hi), l).rgb * 0.0461355316;
    return sum / 9.78619665;
}

fn bent(p: vec2<f32>, bend: vec2<f32>, split: f32, lod: f32) -> vec3<f32> {
    let l = clamp(max(lod, 0.0), 0.0, 11.0);
    let margin = vec2<f32>(0.5 * exp2(l)) / uSize();
    let lo = margin;
    let hi = max(P.a16.zw / uSize() - margin, lo);
    let d0 = p + bend * (1.0 + split);
    let d1 = p + bend;
    let d2 = p + bend * (1.0 - split);
    return vec3<f32>(
        textureSampleLevel(back_tex, back_sampler,
                           clamp((d0 * uUnit()) / uSize(), lo, hi), l).r,
        textureSampleLevel(back_tex, back_sampler,
                           clamp((d1 * uUnit()) / uSize(), lo, hi), l).g,
        textureSampleLevel(back_tex, back_sampler,
                           clamp((d2 * uUnit()) / uSize(), lo, hi), l).b);
}

fn roundRect(p: vec2<f32>, b: vec2<f32>, r: f32) -> f32 {
    let q = abs(p) - b + vec2<f32>(r);
    return length(max(q, vec2<f32>(0.0))) + min(max(q.x, q.y), 0.0) - r;
}

fn bodyRect(p: vec2<f32>, r: vec4<f32>) -> f32 {
    var c: f32;
    if (p.x < 0.0) {
        c = select(r.w, r.x, p.y < 0.0);
    } else {
        c = select(r.z, r.y, p.y < 0.0);
    }
    return roundRect(p, uHalf(), c);
}

fn shape(p: vec2<f32>) -> f32 {
    return bodyRect(p - vec2<f32>(uBodyX(), 0.0), uCorners());
}

fn field(p: vec2<f32>) -> f32 {
    return bodyRect(p - vec2<f32>(uBodyX(), 0.0), uFieldCorners());
}

fn dim1(k: f32) -> f32 { return pow(clamp(k, 0.0, 1.0), 1.0 / 2.2); }
fn dim3(k: vec3<f32>) -> vec3<f32> {
    return pow(clamp(k, vec3<f32>(0.0), vec3<f32>(1.0)), vec3<f32>(1.0 / 2.2));
}

fn heightDist(d: f32, bevel: f32) -> f32 {
    let t = pow(clamp(-d / bevel, 0.0, 1.0), 1.0 / 1.4);
    return sqrt(1.0 - (1.0 - t) * (1.0 - t));
}

fn luma(c: vec3<f32>) -> f32 { return dot(c, vec3<f32>(0.2126, 0.7152, 0.0722)); }

@fragment
fn fs_glass(in: VOut) -> @location(0) vec4<f32> {
    let px = in.dev;
    let local = px / uUnit() - uCenter();
    let dist = shape(local);

    let scale = 1.0;
    let bevel = uBevel();
    let refract = P.a9.z;
    let blurShift = P.a10.w;
    let shadowAmount = P.a7.w;
    let shadowSoft = P.a8.x;
    let shadowOffset = P.a8.y;
    let ny = local.y / uHalf().y;
    let nx = (local.x - uBodyX()) / uHalf().x;
    let ly = local.y;
    let lightDir = uLightDir();
    let mirrorShape = vec3<f32>(P.a13.z, P.a12.w, P.a15.w);

    // Vertical mask over the node (same semantics as the blur).
    // The full range (0..1, the default) is no mask: a glass that fades out
    // over its whole height is never what a caller means.
    var maskV = 1.0;
    if (P.a19.w > P.a19.z && (P.a19.z > 0.0 || P.a19.w < 1.0)) {
        let t = (local.y / uHalf().y) * 0.5 + 0.5;
        maskV = clamp((P.a19.w - t) / max(P.a19.w - P.a19.z, 0.0001), 0.0, 1.0);
    }

    let aa = max(fwidth(dist), 1e-4);
    let mask = 1.0 - smoothstep(-aa, aa, dist);
    // Shadow/alpha only contributes where the glass mask is not fully opaque.
    // Interior pixels skip the shadow SDFs and gamma completely.
    var outsideA = 0.0;
    if (mask < 1.0) {
        // Drop shadow: tight + ambient, kept near the glass, faded before the canvas edge.
        let vFade = smoothstep(-0.1, 0.9, ny) * 0.92 + 0.08;
        let outside = mix(smoothstep(-4.0 * scale, 14.0 * scale, dist), 1.0, P.a8.z);
        let nearS = 1.0 - smoothstep(-6.0 * scale, shadowSoft, shape(local - vec2<f32>(0.0, shadowOffset)));
        let farS = 1.0 - smoothstep(-10.0 * scale, shadowSoft * 1.5, shape(local - vec2<f32>(0.0, shadowOffset * 1.6)));
        let q = in.qpos;
        let border = min(min(q.x, q.y), min(P.a19.x - q.x, P.a19.y - q.y));
        let sh = clamp((nearS + farS) * shadowAmount * vFade * outside, 0.0, 0.85) * smoothstep(0.0, 14.0, border);
        outsideA = 1.0 - dim1(1.0 - sh);
    }
    if (mask <= 0.0) {
        return vec4<f32>(0.0, 0.0, 0.0, outsideA * maskV);
    }

    // Surface the glass lies on: the nearest painted ancestor, as the
    // reference reads its host's parent CSS background.
    let surface = P.a20.rgb;
    var color = P.a17.rgb;
    if (P.a17.w > 0.5) {
        color = select(vec3<f32>(0.0), vec3<f32>(1.0), luma(surface) > 0.5);
    }

    let lit = 1.0;
    let frostCover = P.a11.x;
    let frostBlur = P.a11.y;
    let bendCurve = P.a12.y;
    let edgeBand = P.a12.z;

    // Surface normal from the bevel height field. Reuse the three shape
    // values between the height gradient and the outward direction.
    let e = 1.25 * scale;
    let distx = shape(local + vec2<f32>(e, 0.0));
    let disty = shape(local + vec2<f32>(0.0, e));
    let h = heightDist(dist, bevel);
    let grad = vec2<f32>(heightDist(distx, bevel) - h,
                         heightDist(disty, bevel) - h) / e;
    let normal = normalize(vec3<f32>(-grad * 42.0 * scale, 1.0));
    let depth = clamp(1.0 - h, 0.0, 1.0);
    let edge = 1.0 - smoothstep(0.0, bevel * edgeBand, -dist);
    let dir = normalize(vec2<f32>(distx - dist, disty - dist) + vec2<f32>(1e-6));

    // Refraction: magnify the middle, bend inwards at the rim, split colours slightly.
    var bendEdge = edge;
    var bendDir = dir;
    if (uBand() > 0.0) {
        let fd = field(local);
        let fdx = field(local + vec2<f32>(e, 0.0));
        let fdy = field(local + vec2<f32>(0.0, e));
        bendDir = normalize(vec2<f32>(fdx - fd, fdy - fd) + vec2<f32>(1e-6));
        bendEdge = 1.0 - smoothstep(0.0, uBand(), -fd);
    }
    let magnified = local / (P.a9.w * h + 1.0);
    let bend = -bendDir * refract * pow(bendEdge, bendCurve);
    let split = P.a10.x * 0.35;
    let bendPow = pow(bendEdge, 1.3);
    let lod = max(mix(P.a10.y, P.a10.z, bendPow) + blurShift, 0.0);
    let at = uCenter() + magnified;
    var glass: vec3<f32>;
    if (frostBlur > 0.0 && dist < 1.0) {
        let frost = frosted(at + bend, frostBlur * mix(1.0, P.a11.w, bendPow));
        if (P.a11.z < 1.0) {
            glass = mix(bent(at, bend, split, lod), frost, P.a11.z);
        } else {
            glass = frost;
        }
    } else {
        glass = bent(at, bend, split, lod);
    }
    let vivid = P.a12.x;
    if (vivid != 1.0) {
        glass = max(mix(vec3<f32>(luma(glass)), glass, vivid), vec3<f32>(0.0));
    }

    // Top reflection.
    let top = ((1.0 - smoothstep(-0.05, 0.75, ny)) * (1.0 - nx * 0.12) * P.a6.w * 0.6 + P.a7.x) * lit;
    let topDim = dim3(vec3<f32>(1.0) - vec3<f32>(1.0, 1.0, 0.72) * top);
    glass *= topDim;

    // Frosted resting state: the tint covers what shows through.
    glass = mix(glass, color, frostCover);
    let mirrorShare = 1.0;

    // Inner shading: just inside the rim, a wide band on the left, a deep ring.
    let up = clamp(-dir.y, 0.0, 1.0);
    let right = clamp(dir.x, 0.0, 1.0);
    let left = clamp(-dir.x, 0.0, 1.0);
    let down = clamp(dir.y, 0.0, 1.0);
    let inner = P.a6.z * lit;
    let innerBand = smoothstep(bevel * -0.19, bevel * -0.024, dist);
    glass *= dim3(vec3<f32>(1.0 - innerBand * (up + left * 0.6 + right * 0.3 + down * 0.15) * inner * 2.2));
    let deepBand = smoothstep(bevel * -0.73, bevel * -0.13, dist);
    glass *= dim3(vec3<f32>(1.0 - deepBand * left * inner * 2.0));
    let hx = (dist + bevel * 0.45) / (bevel * 0.26);
    let ring = exp(-hx * hx);
    glass *= dim3(vec3<f32>(1.0 - ring * (right * 0.9 + up * 0.5 + left * 0.4 + down * 0.3) * inner * 1.5));

    // Rim light + fresnel.
    let fresnel = pow(clamp(1.0 - normal.z, 0.0, 1.0), 6.0);
    let rimW = max(uDevicePx() * 1.1, scale) * P.a7.y;
    let rimLine = 1.0 - smoothstep(0.0, rimW * 1.6, abs(dist + rimW * 1.8));
    let fall = exp(-(ly / (30.0 * scale)) * (ly / (30.0 * scale)));
    let studio = right * right * fall * 0.9 + down * down * 0.2 + left * left * 0.55;
    let lightCos = dot(dir, lightDir);
    let facing = clamp(lightCos, 0.0, 1.0);
    let away = clamp(-lightCos, 0.0, 1.0);
    let aimed = facing * facing * 0.9 + away * away * 0.55;
    let lean = P.a8.w * 0.4;
    let rimDir = mix(studio, aimed, lean);
    let front = mix(right, facing, lean);
    let back = mix(left, away, lean);

    // What this point of the glass mirrors (see the original's long comment):
    // the bevel is a curved mirror looking outwards, its look shortening with depth.
    // The master 3-ring x 3-sample cluster (18 around() fetches) is preserved
    // below; only its loop is unrolled and the shared LOD/clamp window hoisted.
    let into = clamp(-dist / mirrorShape.x, 0.0, 1.0);
    let look = mirrorShape.y * (1.0 - into);
    let rimAt = uCenter() + local - dir * dist;
    let across = vec2<f32>(-dir.y, dir.x) * mirrorShape.z * 0.7;
    let mirrors = P.a13.x + P.a13.y > 0.0 && into < 1.0;
    let inside = min(uHalf().x, uHalf().y);
    var seen = vec3<f32>(0.0);
    var under = surface;
    if (mirrors) {
        under = vec3<f32>(0.0);
        // Every around() in the mirror taps the same LOD and clamp window;
        // hoist those once instead of recomputing log2/exp2/clamps per tap.
        let inv_size = 1.0 / uSize();
        let uv_scale = uUnit() * inv_size;
        let ml = clamp(log2(max(mirrorShape.z * uUnit(), 1.0)), 0.0, 11.0);
        let mmargin = vec2<f32>(0.5 * exp2(ml)) * inv_size;
        let mlo = mmargin;
        let mhi = max(P.a16.zw * inv_size - mmargin, mlo);
        {
            let ahead = look * 0.4;
            let w = P.a14[0];
            let at2 = rimAt + dir * ahead;
            let auv = at2 * uv_scale;
            let acuv = across * uv_scale;
            seen += (textureSampleLevel(back_tex, back_sampler, clamp(auv, mlo, mhi), ml).rgb * 0.4 +
                     textureSampleLevel(back_tex, back_sampler, clamp(auv + acuv, mlo, mhi), ml).rgb * 0.3 +
                     textureSampleLevel(back_tex, back_sampler, clamp(auv - acuv, mlo, mhi), ml).rgb * 0.3) * w;
            let below = rimAt - dir * min(ahead, inside);
            let buv = below * uv_scale;
            under += (textureSampleLevel(back_tex, back_sampler, clamp(buv, mlo, mhi), ml).rgb * 0.4 +
                      textureSampleLevel(back_tex, back_sampler, clamp(buv + acuv, mlo, mhi), ml).rgb * 0.3 +
                      textureSampleLevel(back_tex, back_sampler, clamp(buv - acuv, mlo, mhi), ml).rgb * 0.3) * w;
        }
        {
            let ahead = look * 0.7;
            let w = P.a14[1];
            let at2 = rimAt + dir * ahead;
            let auv = at2 * uv_scale;
            let acuv = across * uv_scale;
            seen += (textureSampleLevel(back_tex, back_sampler, clamp(auv, mlo, mhi), ml).rgb * 0.4 +
                     textureSampleLevel(back_tex, back_sampler, clamp(auv + acuv, mlo, mhi), ml).rgb * 0.3 +
                     textureSampleLevel(back_tex, back_sampler, clamp(auv - acuv, mlo, mhi), ml).rgb * 0.3) * w;
            let below = rimAt - dir * min(ahead, inside);
            let buv = below * uv_scale;
            under += (textureSampleLevel(back_tex, back_sampler, clamp(buv, mlo, mhi), ml).rgb * 0.4 +
                      textureSampleLevel(back_tex, back_sampler, clamp(buv + acuv, mlo, mhi), ml).rgb * 0.3 +
                      textureSampleLevel(back_tex, back_sampler, clamp(buv - acuv, mlo, mhi), ml).rgb * 0.3) * w;
        }
        {
            let ahead = look * 1;
            let w = P.a14[2];
            let at2 = rimAt + dir * ahead;
            let auv = at2 * uv_scale;
            let acuv = across * uv_scale;
            seen += (textureSampleLevel(back_tex, back_sampler, clamp(auv, mlo, mhi), ml).rgb * 0.4 +
                     textureSampleLevel(back_tex, back_sampler, clamp(auv + acuv, mlo, mhi), ml).rgb * 0.3 +
                     textureSampleLevel(back_tex, back_sampler, clamp(auv - acuv, mlo, mhi), ml).rgb * 0.3) * w;
            let below = rimAt - dir * min(ahead, inside);
            let buv = below * uv_scale;
            under += (textureSampleLevel(back_tex, back_sampler, clamp(buv, mlo, mhi), ml).rgb * 0.4 +
                      textureSampleLevel(back_tex, back_sampler, clamp(buv + acuv, mlo, mhi), ml).rgb * 0.3 +
                      textureSampleLevel(back_tex, back_sampler, clamp(buv - acuv, mlo, mhi), ml).rgb * 0.3) * w;
        }
    }
    let lies = abs(under - surface);
    under = mix(surface, under, smoothstep(P.a16.x, P.a16.y, max(max(lies.r, lies.g), lies.b)));
    // The light is white where it lands; the far side and the bottom take the surroundings' colour.
    let seenMax = max(max(seen.r, seen.g), seen.b);
    let bounce = mix(vec3<f32>(1.0), seen / max(seenMax, 1e-3), smoothstep(0.08, 0.5, seenMax) * P.a15.y);
    var rimCol = mix(vec3<f32>(1.0), bounce, down * 0.6);
    rimCol = mix(rimCol, bounce * P.a15.x, back * 0.85);
    glass += rimCol * (rimLine * rimDir * P.a6.x + fresnel * front * P.a7.z * step(0.001, P.a6.x)) * lit;

    // Reflection: the rim mirrors what differs from what the glass lies on.
    let differs = (seen - under) * P.a14.w;
    var much = max(max(abs(differs.r), abs(differs.g)), abs(differs.b));
    let hue = differs / max(much, 1e-4);
    much = min(much, 1.0);
    let band = pow(1.0 - into, P.a15.z) * P.a13.y * smoothstep(0.0, rimW * 1.8, -dist);
    var mirror = 0.0;
    if (mirrors) {
        mirror = min(lit * max(rimLine * P.a13.x, band), 1.0) * much * mirrorShare;
    }
    glass *= vec3<f32>(1.0) - max(-hue, vec3<f32>(0.0)) * mirror * P.a13.w;
    glass += max(clamp(under + hue, vec3<f32>(0.0), vec3<f32>(1.0)) - glass, vec3<f32>(0.0)) * mirror;

    // Caustic: warm light gathering inside the bottom edge.
    glass += vec3<f32>(1.0, 0.92, 0.86) * smoothstep(0.72, 0.98, depth) * down * P.a6.y * lit;

    // Premultiplied: outside is black at the shadow's alpha, inside the glass is opaque.
    let outOpacity = clamp(P.a20.w, 0.0, 1.0);
    let a = mix(outsideA, 1.0, mask) * maskV * outOpacity;
    return vec4<f32>(clamp(glass, vec3<f32>(0.0), vec3<f32>(1.0)) * mask * maskV * outOpacity, a);
}