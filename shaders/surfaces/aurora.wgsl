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

fn noise(p: vec2<f32>) -> f32 {
    let i = floor(p);
    let f = fract(p);
    let w = f * f * (3.0 - 2.0 * f);
    let a = hash21(i);
    let b = hash21(i + vec2<f32>(1.0, 0.0));
    let c = hash21(i + vec2<f32>(0.0, 1.0));
    let d = hash21(i + vec2<f32>(1.0, 1.0));
    return mix(mix(a, b, w.x), mix(c, d, w.x), w.y);
}

fn curtain(uv: vec2<f32>, t: f32, seed: f32) -> f32 {
    let n = noise(vec2<f32>(uv.x * 3.0 + seed * 7.0, uv.y * 2.2 - t * 0.35));
    let wave = sin(uv.x * 5.5 + t * 0.9 + seed * 3.1 + n * 2.4);
    let fold = smoothstep(0.0, 1.0, 0.5 + 0.5 * wave);
    let vertical = exp(-pow(abs(uv.y - (0.28 + 0.24 * wave + 0.12 * n)), 2.0) * 3.2);
    return fold * vertical;
}

@fragment
fn fs_main(in: VSOut) -> @location(0) vec4<f32> {
    let speed = u.params[0].x;
    let amplitude = u.params[0].y;
    let density = u.params[0].z;
    let intensity = u.params[0].w;
    let t = u.time * speed;
    let aspect = u.rect_size.x / max(u.rect_size.y, 1.0);
    let uv = vec2<f32>(in.uv.x * aspect, in.uv.y);

    let ca = u.params[1].rgb;
    let cb = u.params[2].rgb;
    let cc = u.params[3].rgb;
    let bg = u.params[4].rgb;

    let c1 = curtain(uv * vec2<f32>(density, 1.0), t, 0.0);
    let c2 = curtain(uv * vec2<f32>(density * 1.35, 1.15) + vec2<f32>(0.7, 0.1), t * 1.18 + 2.0, 1.0);
    let c3 = curtain(uv * vec2<f32>(density * 0.75, 0.9) + vec2<f32>(1.9, 0.4), t * 0.83 + 4.0, 2.0);

    var col = bg;
    col += ca * c1 * amplitude * 1.55;
    col += cb * c2 * amplitude * 1.35;
    col += cc * c3 * amplitude * 1.15;
    let glow = pow(max(c1 + c2 * 0.7 + c3 * 0.5, 0.0), 2.0) * 0.22;
    col += mix(cb, ca, 0.5) * glow;
    col *= intensity;
    let vignette = smoothstep(1.35, 0.25, length(in.uv - vec2<f32>(0.5)) * 1.45);
    col *= mix(0.72, 1.0, vignette);
    col += (hash21(in.pos.xy + u.time) - 0.5) / 255.0;
    return vec4<f32>(clamp(col, vec3<f32>(0.0), vec3<f32>(1.0)), 1.0);
}
