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

@fragment
fn fs_main(in: VSOut) -> @location(0) vec4<f32> {
    let speed = u.params[0].x;
    let scale = u.params[0].y;
    let warp = u.params[0].z;
    let contrast = u.params[0].w;
    let ca = u.params[1].rgb;
    let cb = u.params[2].rgb;
    let cc = u.params[3].rgb;
    let bg = u.params[4].rgb;

    let aspect = u.rect_size.x / max(u.rect_size.y, 1.0);
    let p = vec2<f32>((in.uv.x - 0.5) * aspect, in.uv.y - 0.5) * scale * 2.0;
    let t = u.time * speed;
    let v1 = sin(p.x * 1.7 + t);
    let v2 = sin(p.y * 1.9 - t * 1.2);
    let v3 = sin((p.x + p.y) * 1.3 + t * 0.7);
    let cx = p.x + warp * 0.45 * sin(p.y * 1.1 + t * 0.8);
    let cy = p.y + warp * 0.45 * cos(p.x * 1.2 - t * 0.6);
    let v4 = sin(length(vec2<f32>(cx, cy)) * 2.4 - t * 1.6);
    let k = 0.5 + 0.125 * (v1 + v2 + v3 + v4);
    let a = 0.5 + 0.5 * sin(k * 6.2831853 + t * 0.4);
    let b = 0.5 + 0.5 * cos(k * 4.712389 - t * 0.3);
    var col = mix(ca, cb, smoothstep(0.0, 1.0, a));
    col = mix(col, cc, smoothstep(0.35, 1.0, b) * 0.45);
    col = (col - 0.5) * contrast + 0.5;
    col = mix(bg, col, clamp(0.55 + 0.45 * abs(sin(k * 3.14159265)), 0.0, 1.0));
    return vec4<f32>(clamp(col, vec3<f32>(0.0), vec3<f32>(1.0)), 1.0);
}
