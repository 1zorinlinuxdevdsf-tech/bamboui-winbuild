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
    let lod = max(log2(sigma * 0.8 * uUnit()) - 0.5, 0.0);
    var sum = vec3<f32>(0.0);
    var total = 0.0;
    for (var i = 0; i < 32; i = i + 1) {
        let f = f32(i) + 0.5;
        let r = sqrt(f / 32.0) * 2.5 * sigma;
        let a = f * 2.39996323;
        let w = exp(-0.5 * r * r / (sigma * sigma));
        sum += backdrop(toUv(p + r * vec2<f32>(cos(a), sin(a))), lod) * w;
        total += w;
    }
    return sum / total;
}

fn bent(p: vec2<f32>, bend: vec2<f32>, split: f32, lod: f32) -> vec3<f32> {
    return vec3<f32>(
        backdrop(toUv(p + bend * (1.0 + split)), lod).r,
        backdrop(toUv(p + bend), lod).g,
        backdrop(toUv(p + bend * (1.0 - split)), lod).b);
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

fn height(p: vec2<f32>, bevel: f32) -> f32 {
    let t = pow(clamp(-shape(p) / bevel, 0.0, 1.0), 1.0 / 1.4);
    return sqrt(1.0 - (1.0 - t) * (1.0 - t));
}

fn luma(c: vec3<f32>) -> f32 { return dot(c, vec3<f32>(0.2126, 0.7152, 0.0722)); }

@fragment
fn fs_glass(in: VOut) -> @location(0) vec4<f32> {
    let px = in.dev;
    let local = px / uUnit() - uCenter();
    let dist = shape(local);

    // Surface the glass lies on: the nearest painted ancestor, as the
    // reference reads its host's parent CSS background.
    let surface = P.a20.rgb;
    var color = P.a17.rgb;
    if (P.a17.w > 0.5) {
        color = select(vec3<f32>(0.0), vec3<f32>(1.0), luma(surface) > 0.5);
    }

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

    // Drop shadow: tight + ambient, kept near the glass, faded before the canvas edge.
    let vFade = smoothstep(-0.1, 0.9, ny) * 0.92 + 0.08;
    let outside = mix(smoothstep(-4.0 * scale, 14.0 * scale, dist), 1.0, P.a8.z);
    let nearS = 1.0 - smoothstep(-6.0 * scale, shadowSoft, shape(local - vec2<f32>(0.0, shadowOffset)));
    let farS = 1.0 - smoothstep(-10.0 * scale, shadowSoft * 1.5, shape(local - vec2<f32>(0.0, shadowOffset * 1.6)));
    let q = in.qpos;
    let border = min(min(q.x, q.y), min(P.a19.x - q.x, P.a19.y - q.y));
    let sh = clamp((nearS + farS) * shadowAmount * vFade * outside, 0.0, 0.85) * smoothstep(0.0, 14.0, border);
    let outsideA = 1.0 - dim1(1.0 - sh);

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
    if (mask <= 0.0) {
        return vec4<f32>(0.0, 0.0, 0.0, outsideA * maskV);
    }

    let lit = 1.0;
    let frostCover = P.a11.x;
    let frostBlur = P.a11.y;
    let bendCurve = P.a12.y;
    let edgeBand = P.a12.z;

    // Surface normal from the bevel height field.
    let e = 1.25 * scale;
    let h = height(local, bevel);
    let grad = vec2<f32>(height(local + vec2<f32>(e, 0.0), bevel) - h,
                         height(local + vec2<f32>(0.0, e), bevel) - h) / e;
    let normal = normalize(vec3<f32>(-grad * 42.0 * scale, 1.0));
    let depth = clamp(1.0 - h, 0.0, 1.0);
    let edge = 1.0 - smoothstep(0.0, bevel * edgeBand, -dist);
    let dir = normalize(vec2<f32>(shape(local + vec2<f32>(e, 0.0)) - dist,
                                  shape(local + vec2<f32>(0.0, e)) - dist) + vec2<f32>(1e-6));

    // Refraction: magnify the middle, bend inwards at the rim, split colours slightly.
    var bendEdge = edge;
    var bendDir = dir;
    if (uBand() > 0.0) {
        let fd = field(local);
        bendDir = normalize(vec2<f32>(field(local + vec2<f32>(e, 0.0)) - fd,
                                      field(local + vec2<f32>(0.0, e)) - fd) + vec2<f32>(1e-6));
        bendEdge = 1.0 - smoothstep(0.0, uBand(), -fd);
    }
    let magnified = local / (P.a9.w * h + 1.0);
    let bend = -bendDir * refract * pow(bendEdge, bendCurve);
    let split = P.a10.x * 0.35;
    let lod = max(mix(P.a10.y, P.a10.z, pow(bendEdge, 1.3)) + blurShift, 0.0);
    let at = uCenter() + magnified;
    var glass: vec3<f32>;
    if (frostBlur > 0.0 && dist < 1.0) {
        let frost = frosted(at + bend, frostBlur * mix(1.0, P.a11.w, pow(bendEdge, 1.3)));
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
        for (var i = 0; i < 3; i = i + 1) {
            let ahead = look * (0.4 + 0.3 * f32(i));
            let w = P.a14[i];
            let at2 = rimAt + dir * ahead;
            seen += (around(at2, mirrorShape.z) * 0.4 + around(at2 + across, mirrorShape.z) * 0.3 +
                     around(at2 - across, mirrorShape.z) * 0.3) * w;
            let below = rimAt - dir * min(ahead, inside);
            under += (around(below, mirrorShape.z) * 0.4 + around(below + across, mirrorShape.z) * 0.3 +
                      around(below - across, mirrorShape.z) * 0.3) * w;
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
    let a = mix(outsideA, 1.0, mask) * maskV;
    return vec4<f32>(clamp(glass, vec3<f32>(0.0), vec3<f32>(1.0)) * mask * maskV, a);
}