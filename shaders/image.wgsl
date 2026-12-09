// BamboUI · image pipeline
// Instanced RGBA quads for full-color SVG icons, raster images and GIF frames.
//
// The texture is straight alpha; the fragment shader premultiplies it and
// applies the per-instance tint. The render pipeline blends One / OneMinusSrcAlpha.

struct Globals {
    resolution: vec2<f32>,
    _pad: vec2<f32>,
};

@group(0) @binding(0) var<uniform> globals: Globals;

struct Image {
    rect: vec4<f32>,   // x, y, w, h (logical px)
    uv: vec4<f32>,     // u0, v0, u1, v1
    tint: vec4<f32>,   // straight rgb + opacity
    clip: vec4<f32>,   // x, y, w, h; w/h <= 0 means no clip
    radius: vec4<f32>, // tl, tr, br, bl; all zero means a plain rectangle
};

@group(0) @binding(1) var<storage, read> images: array<Image>;
@group(0) @binding(2) var image_tex: texture_2d<f32>;
@group(0) @binding(3) var image_sampler: sampler;

// Tint and radii are flat varyings: the fragment shader samples the texture
// and evaluates the corner coverage, never reloading the storage buffer.
struct VSOut {
    @builtin(position) position: vec4<f32>,
    @location(0) world: vec2<f32>,
    @location(1) uv: vec2<f32>,
    @location(2) @interpolate(flat) rect: vec4<f32>,
    @location(3) @interpolate(flat) tint: vec4<f32>,
    @location(4) @interpolate(flat) radius: vec4<f32>,
};

const QUAD: array<vec2<f32>, 6> = array<vec2<f32>, 6>(
    vec2<f32>(0.0, 0.0), vec2<f32>(1.0, 0.0), vec2<f32>(0.0, 1.0),
    vec2<f32>(1.0, 0.0), vec2<f32>(1.0, 1.0), vec2<f32>(0.0, 1.0),
);

@vertex
fn vs_main(@builtin(vertex_index) vid: u32,
           @builtin(instance_index) iid: u32) -> VSOut {
    let img = images[iid];
    let q = QUAD[vid];

    var origin = vec2<f32>(img.rect.x, img.rect.y);
    var size = vec2<f32>(img.rect.z, img.rect.w);
    var uv0 = img.uv.xy;
    var uv1 = img.uv.zw;

    if (img.clip.z > 0.0 && img.clip.w > 0.0) {
        let lo = max(origin, vec2<f32>(img.clip.x, img.clip.y));
        let hi = min(origin + size,
                     vec2<f32>(img.clip.x + img.clip.z, img.clip.y + img.clip.w));
        if (hi.x <= lo.x || hi.y <= lo.y) {
            var culled: VSOut;
            culled.position = vec4<f32>(2.0, 2.0, 2.0, 1.0);
            culled.world = vec2<f32>(0.0);
            culled.uv = img.uv.xy;
            culled.rect = img.rect;
            culled.tint = img.tint;
            culled.radius = img.radius;
            return culled;
        }
        let inv = vec2<f32>(1.0) /
                  max(vec2<f32>(img.rect.z, img.rect.w), vec2<f32>(0.000001, 0.000001));
        uv0 = mix(img.uv.xy, img.uv.zw, (lo - origin) * inv);
        uv1 = mix(img.uv.xy, img.uv.zw, (hi - origin) * inv);
        origin = lo;
        size = hi - lo;
    }

    let p = origin + q * size;

    var out: VSOut;
    out.position = vec4<f32>(
        (p.x / globals.resolution.x) * 2.0 - 1.0,
        1.0 - (p.y / globals.resolution.y) * 2.0,
        0.0, 1.0);
    out.world = p;
    out.uv = mix(uv0, uv1, q);
    out.rect = img.rect;
    out.tint = img.tint;
    out.radius = img.radius;
    return out;
}

fn sd_rounded_box(p: vec2<f32>, half: vec2<f32>, r: vec4<f32>) -> f32 {
    let radius = select(select(r.x, r.w, p.y > 0.0),
                        select(r.y, r.z, p.y > 0.0),
                        p.x > 0.0);
    let rr = min(radius, min(half.x, half.y));
    let q = abs(p) - half + vec2<f32>(rr, rr);
    return length(max(q, vec2<f32>(0.0))) + min(max(q.x, q.y), 0.0) - rr;
}

@fragment
fn fs_main(in: VSOut) -> @location(0) vec4<f32> {
    // Derivatives and texture fetches both require uniform control flow, so
    // they come first and the radius check only skips arithmetic.
    let aa = max(fwidth(in.world.x) * 0.5, 0.25);
    let texel = textureSample(image_tex, image_sampler, in.uv);

    // No corner radius: the quad is the shape, so there is no edge to resolve.
    // This is what most raster images and every GIF frame take.
    if (max(max(in.radius.x, in.radius.y),
            max(in.radius.z, in.radius.w)) <= 0.0) {
        let flat_alpha = texel.a * in.tint.a;
        return vec4<f32>(texel.rgb * in.tint.rgb * flat_alpha, flat_alpha);
    }

    let half = vec2<f32>(in.rect.z, in.rect.w) * 0.5;
    let local = in.world - vec2<f32>(in.rect.x, in.rect.y) - half;
    let d = sd_rounded_box(local, half, in.radius);
    let edge = 1.0 - smoothstep(-aa, aa, d);
    let a = texel.a * in.tint.a * edge;
    return vec4<f32>(texel.rgb * in.tint.rgb * a, a);
}
