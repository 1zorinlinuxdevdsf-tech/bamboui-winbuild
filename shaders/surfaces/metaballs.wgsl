struct SurfaceUniforms {
    resolution: vec2<f32>,
    rect_size: vec2<f32>,
    time: f32,
    scale: f32,
    pointer: vec2<f32>,
    colors: array<vec4<f32>, 4>,
    params: array<vec4<f32>, 8>,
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

fn hash21(p: vec2<f32>) -> f32 {
    var p3 = fract(vec3<f32>(p.xyx) * 0.1031);
    p3 += dot(p3, p3.yzx + 33.33);
    return fract((p3.x + p3.y) * p3.z);
}

fn vnoise(p: vec2<f32>) -> f32 {
    let i = floor(p);
    let f = fract(p);
    let w = f * f * (3.0 - 2.0 * f);
    return mix(mix(hash21(i), hash21(i + vec2<f32>(1.0, 0.0)), w.x),
               mix(hash21(i + vec2<f32>(0.0, 1.0)), hash21(i + vec2<f32>(1.0, 1.0)), w.x), w.y);
}

fn fbm(p: vec2<f32>) -> f32 {
    var v = 0.0;
    var amp = 0.5;
    var q = p;
    for (var i = 0; i < 4; i = i + 1) {
        v += amp * vnoise(q);
        q = q * 2.03 + vec2<f32>(1.7, 9.2);
        amp *= 0.5;
    }
    return v;
}

@fragment
fn fs_main(in: VSOut) -> @location(0) vec4<f32> {
    let speed = u.params[0].x;
    let scale = u.params[0].y;
    let threshold = u.params[0].z;
    let softness = u.params[0].w;
    let ca = u.params[1].rgb;
    let cb = u.params[2].rgb;
    let bg = u.params[3].rgb;

    let aspect = u.rect_size.x / max(u.rect_size.y, 1.0);
    let p = vec2<f32>(in.uv.x * aspect, in.uv.y) * scale;
    let t = u.time * speed;
    let a = fbm(p + vec2<f32>(t * 0.35, -t * 0.22));
    let b = fbm(p * 1.8 + vec2<f32>(-t * 0.28, t * 0.31) + a * 0.8);
    let field = a * 0.65 + b * 0.45;
    let mask = smoothstep(threshold - softness, threshold + softness, field);
    let edge = exp(-pow((field - threshold) / max(softness * 0.75, 0.001), 2.0));
    let shade = smoothstep(threshold, threshold + 0.3, field);
    var col = bg;
    col = mix(col, mix(cb, ca, shade), mask);
    col += mix(ca, cb, 0.5) * edge * 0.55;
    col += (hash21(in.pos.xy + u.time * 60.0) - 0.5) / 180.0;
    return vec4<f32>(clamp(col, vec3<f32>(0.0), vec3<f32>(1.0)), 1.0);
}
