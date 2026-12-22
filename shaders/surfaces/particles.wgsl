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

fn hash22(p: vec2<f32>) -> vec2<f32> {
    return vec2<f32>(hash21(p), hash21(p + vec2<f32>(17.31, 9.17)));
}

@fragment
fn fs_main(in: VSOut) -> @location(0) vec4<f32> {
    let density = u.params[0].x;
    let speed = u.params[0].y;
    let size = u.params[0].z;
    let twinkle = u.params[0].w;
    let ca = u.params[1].rgb;
    let cb = u.params[2].rgb;
    let bg = u.params[3].rgb;

    let cell = mix(58.0, 16.0, density);
    let base = in.local + vec2<f32>(0.0, u.time * speed * 10.0);
    let id = floor(base / cell);
    let f = fract(base / cell);
    let rnd = hash22(id);

    var acc = vec3<f32>(0.0);
    var alpha = 0.0;
    for (var oy = -1; oy <= 1; oy = oy + 1) {
        for (var ox = -1; ox <= 1; ox = ox + 1) {
            let off = vec2<f32>(f32(ox), f32(oy));
            let nid = id + off;
            let r1 = hash22(nid);
            let r2 = hash22(nid + vec2<f32>(3.1, 7.7));
            let drift = vec2<f32>(sin(u.time * speed * 0.7 + r1.x * 6.2831),
                                  cos(u.time * speed * 0.6 + r1.y * 6.2831)) * 0.18;
            let center = off + 0.18 + r1 * 0.64 + drift;
            let d = length((f - center) * cell);
            let rad = size * u.scale * (0.55 + r2.x * 0.9);
            let core = exp(-pow(d / max(rad, 0.35), 2.0));
            let phase = u.time * speed * (0.8 + r2.y * 2.2) * twinkle + r1.x * 6.2831;
            let tw = 0.45 + 0.55 * (0.5 + 0.5 * sin(phase));
            let fade = smoothstep(0.0, 0.18, r2.y) * (0.35 + 0.65 * r1.y);
            let c = mix(ca, cb, r1.x);
            acc += c * core * tw * fade;
            alpha = max(alpha, core * tw * fade);
        }
    }
    let glow = exp(-pow(length(in.uv - vec2<f32>(0.5)), 2.0) * 3.0) * 0.12;
    var col = bg + mix(ca, cb, 0.5) * glow + acc * 1.15;
    if (u.pointer.x > -1000.0) {
        let pd = length(in.local - u.pointer);
        col += mix(ca, cb, 0.4) * exp(-pow(pd / 110.0, 2.0)) * 0.08;
    }
    return vec4<f32>(clamp(col, vec3<f32>(0.0), vec3<f32>(1.0)), 1.0);
}
