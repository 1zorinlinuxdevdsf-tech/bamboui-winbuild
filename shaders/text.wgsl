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

// BamboUI · text pipeline
// Instanced glyph quads sampling an R8 glyph atlas.

struct Globals {
    resolution: vec2<f32>,
    _pad: vec2<f32>,
};

@group(0) @binding(0) var<uniform> globals: Globals;

struct Glyph {
    rect: vec4<f32>,   // x, y, w, h (logical px)
    uv: vec4<f32>,     // u0, v0, u1, v1
    color: vec4<f32>,  // premultiplied
    clip: vec4<f32>,   // x, y, w, h; w/h <= 0 means no clip
    params: vec4<f32>, // x: 1 = premultiplied color glyph (emoji), y: 1 = transformed quad
    quad0: vec4<f32>,  // tl.xy, tr.xy (projected screen space)
    quad1: vec4<f32>,  // br.xy, bl.xy
    quadw: vec4<f32>,  // homogeneous w at tl, tr, br, bl
};

@group(0) @binding(1) var<storage, read> glyphs: array<Glyph>;
@group(0) @binding(2) var atlas_tex: texture_2d<f32>;
@group(0) @binding(3) var atlas_sampler: sampler;

struct TextGradient {
    box: vec4<f32>,
    c_from: vec4<f32>,
    c_to: vec4<f32>,
    mid0: vec4<f32>,
    mid1: vec4<f32>,
    pos: vec4<f32>,
    info: vec4<f32>,
    axis: vec4<f32>,
};
@group(0) @binding(4) var<storage, read> text_gradients: array<TextGradient>;

struct TextStop {
    color: vec4<f32>,
    posv: vec4<f32>, // x: position 0..1
};
@group(0) @binding(5) var<storage, read> text_stops: array<TextStop>;

// The colour arrives as a flat varying, so a glyph fragment samples the atlas
// and nothing else: no storage-buffer load per pixel.
struct VSOut {
    @builtin(position) position: vec4<f32>,
    @location(0) uv: vec2<f32>,
    @location(1) @interpolate(flat) color: vec4<f32>,
    @location(2) @interpolate(flat) params: vec4<f32>,
    @location(3) world: vec2<f32>,
    @location(4) @interpolate(flat) clipv: vec4<f32>,
};

const QUAD: array<vec2<f32>, 6> = array<vec2<f32>, 6>(
    vec2<f32>(0.0, 0.0), vec2<f32>(1.0, 0.0), vec2<f32>(0.0, 1.0),
    vec2<f32>(1.0, 0.0), vec2<f32>(1.0, 1.0), vec2<f32>(0.0, 1.0),
);

@vertex
fn vs_main(@builtin(vertex_index) vid: u32,
           @builtin(instance_index) iid: u32) -> VSOut {
    let g = glyphs[iid];
    let q = QUAD[vid];

    if (g.params.y > 0.5) {
        var corner = vec4<f32>(g.quad0.x, g.quad0.y, g.quadw.x, 1.0);
        if (q.x > 0.5 && q.y < 0.5) {
            corner = vec4<f32>(g.quad0.z, g.quad0.w, g.quadw.y, 1.0);
        } else if (q.x > 0.5 && q.y > 0.5) {
            corner = vec4<f32>(g.quad1.x, g.quad1.y, g.quadw.z, 1.0);
        } else if (q.x < 0.5 && q.y > 0.5) {
            corner = vec4<f32>(g.quad1.z, g.quad1.w, g.quadw.w, 1.0);
        }
        let w = max(corner.z, 0.0001);
        let ndc = vec2<f32>((corner.x / globals.resolution.x) * 2.0 - 1.0,
                            1.0 - (corner.y / globals.resolution.y) * 2.0);
        var out: VSOut;
        out.position = vec4<f32>(ndc.x * w, ndc.y * w, 0.0, w);
        out.uv = mix(g.uv.xy, g.uv.zw, q);
        out.color = g.color;
        out.params = g.params;
        out.world = corner.xy;
        out.clipv = g.clip;
        return out;
    }

    var origin = vec2<f32>(g.rect.x, g.rect.y);
    var size = vec2<f32>(g.rect.z, g.rect.w);
    var uv0 = g.uv.xy;
    var uv1 = g.uv.zw;

    // Clip by shrinking the quad: a glyph outside its viewport rasterises no
    // fragments at all, and no texture is fetched for it.
    if (g.clip.z > 0.0 && g.clip.w > 0.0) {
        let lo = max(origin, vec2<f32>(g.clip.x, g.clip.y));
        let hi = min(origin + size,
                     vec2<f32>(g.clip.x + g.clip.z, g.clip.y + g.clip.w));
        if (hi.x <= lo.x || hi.y <= lo.y) {
            var culled: VSOut;
            culled.position = vec4<f32>(2.0, 2.0, 2.0, 1.0);
            culled.uv = g.uv.xy;
            culled.color = g.color;
            culled.params = g.params;
            culled.world = vec2<f32>(0.0);
            culled.clipv = g.clip;
            return culled;
        }
        // The visible part keeps the texture coordinates of the whole quad,
        // so a half-clipped glyph still samples the right texels.
        let inv = vec2<f32>(1.0) /
                  max(vec2<f32>(g.rect.z, g.rect.w), vec2<f32>(0.000001, 0.000001));
        uv0 = mix(g.uv.xy, g.uv.zw, (lo - origin) * inv);
        uv1 = mix(g.uv.xy, g.uv.zw, (hi - origin) * inv);
        origin = lo;
        size = hi - lo;
    }

    let p = origin + q * size;

    var out: VSOut;
    out.position = vec4<f32>(
        (p.x / globals.resolution.x) * 2.0 - 1.0,
        1.0 - (p.y / globals.resolution.y) * 2.0,
        0.0, 1.0);
    out.uv = mix(uv0, uv1, q);
    out.color = g.color;
    out.params = g.params;
    out.world = p;
    out.clipv = g.clip;
    return out;
}

// Contrast + gamma correction for glyph coverage, adapted from Windows
// Terminal and GPUI (zed-industries/gpui, MIT). Blending happens in sRGB
// space, so raw coverage makes text look too thin or too heavy depending on
// the background; this restores the intended perceptual weight.
const GAMMA_RATIOS: vec4<f32> = vec4<f32>(0.14805, -0.89468, 1.47588, -0.32467);
const GRAYSCALE_ENHANCED_CONTRAST: f32 = 1.0;

fn color_brightness(color: vec3<f32>) -> f32 {
    // REC. 601 luminance: perceived brightness of the text colour.
    return dot(color, vec3<f32>(0.30, 0.59, 0.11));
}

fn light_on_dark_contrast(enhanced_contrast: f32, color: vec3<f32>) -> f32 {
    let brightness = color_brightness(color);
    // Dark text on a light background gets the full contrast boost; light
    // text on dark already reads heavy and gets none.
    let multiplier = clamp(4.0 * (0.75 - brightness), 0.0, 1.0);
    return enhanced_contrast * multiplier;
}

fn enhance_contrast(alpha: f32, k: f32) -> f32 {
    return alpha * (k + 1.0) / (alpha * k + 1.0);
}

fn apply_alpha_correction(a: f32, b: f32, g: vec4<f32>) -> f32 {
    let brightness_adjustment = g.x * b + g.y;
    let correction = brightness_adjustment * a + (g.z * b + g.w);
    return a + a * (1.0 - a) * correction;
}

@fragment
fn fs_main(in: VSOut) -> @location(0) vec4<f32> {
    // RGBA atlas: R/G/B carry per-subpixel coverage (LCD) or replicated
    // grayscale coverage. Using the RGB mask preserves horizontal subpixel
    // sharpness (Chromium-style); the alpha is the max coverage so blending
    // stays correct at edges.
    let mask = textureSample(atlas_tex, atlas_sampler, in.uv);
    if (in.params.y > 0.5 && in.clipv.z > 0.0 && in.clipv.w > 0.0) {
        if (in.world.x < in.clipv.x || in.world.x > in.clipv.x + in.clipv.z ||
            in.world.y < in.clipv.y || in.world.y > in.clipv.y + in.clipv.w) {
            discard;
        }
    }
    // Color glyphs (emoji) are premultiplied texels: emit as-is, no tint.
    if (in.params.x > 0.5) {
        return vec4<f32>(mask.rgb * in.color.a, mask.a * in.color.a);
    }
    var fill = in.color;
    if (in.params.z > 0.5) {
        let gi = u32(in.params.z + 0.5) - 1u;
        let g = text_gradients[gi];
        let size = max(vec2<f32>(g.box.z, g.box.w), vec2<f32>(0.0001, 0.0001));
        let uv = (in.world - g.box.xy) / size;
        if (g.box.z > 0.0 && g.box.w > 0.0) {
            var t = 0.0;
            if (g.info.x > 0.5) {
                let c = g.axis.xy;
                let rr = max(g.axis.zw, vec2<f32>(0.0001, 0.0001));
                t = clamp(length((uv - c) / rr), 0.0, 1.0);
            } else {
                t = clamp(dot(uv - vec2<f32>(0.5), g.axis.xy) + 0.5, 0.0, 1.0);
            }
            let p0 = g.pos.x; let p1 = g.pos.y; let p2 = g.pos.z; let p3 = g.pos.w;
            if (g.info.y > 4.5) {
                let base = u32(g.info.z + 0.5);
                let count = u32(g.info.w + 0.5);
                if (count >= 2u) {
                    var picked = false;
                    for (var i = 0u; i + 1u < count; i = i + 1u) {
                        let a = text_stops[base + i];
                        let b = text_stops[base + i + 1u];
                        if (t <= b.posv.x || i + 2u >= count) {
                            let span = max(b.posv.x - a.posv.x, 0.0001);
                            let k = clamp((t - a.posv.x) / span, 0.0, 1.0);
                            fill = mix(a.color, b.color, k);
                            picked = true;
                            break;
                        }
                    }
                    if (!picked) { fill = text_stops[base].color; }
                }
            } else if (g.info.y < 2.5) {
                fill = mix(g.c_from, g.c_to, clamp((t - p0) / max(p1 - p0, 0.0001), 0.0, 1.0));
            } else if (g.info.y < 3.5) {
                if (t <= p1) { fill = mix(g.c_from, g.mid0, clamp((t - p0) / max(p1 - p0, 0.0001), 0.0, 1.0)); }
                else { fill = mix(g.mid0, g.c_to, clamp((t - p1) / max(p2 - p1, 0.0001), 0.0, 1.0)); }
            } else {
                if (t <= p1) { fill = mix(g.c_from, g.mid0, clamp((t - p0) / max(p1 - p0, 0.0001), 0.0, 1.0)); }
                else if (t <= p2) { fill = mix(g.mid0, g.mid1, clamp((t - p1) / max(p2 - p1, 0.0001), 0.0, 1.0)); }
                else { fill = mix(g.mid1, g.c_to, clamp((t - p2) / max(p3 - p2, 0.0001), 0.0, 1.0)); }
            }
        }
    }
    let cov = mask.rgb;
    let alpha = max(cov.r, max(cov.g, cov.b));
    let k = light_on_dark_contrast(GRAYSCALE_ENHANCED_CONTRAST, fill.rgb);
    let corrected = apply_alpha_correction(enhance_contrast(alpha, k),
                                          color_brightness(fill.rgb),
                                          GAMMA_RATIOS);
    // Keep the per-channel shape of the mask while the overall opacity follows
    // the corrected coverage.
    let ratio = select(0.0, corrected / max(alpha, 1e-5), alpha > 0.0);
    return vec4<f32>(fill.rgb * cov * ratio, fill.a * corrected);
}
