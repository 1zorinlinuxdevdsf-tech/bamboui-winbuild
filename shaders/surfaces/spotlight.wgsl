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
    let angle_width = max(u.params[0].y, 0.01);
    let softness = max(u.params[0].z, 0.01);
    let intensity = u.params[0].w;
    let beam_col = u.params[1].rgb;
    let edge_col = u.params[2].rgb;
    let bg = u.params[3].rgb;

    let p = in.local - u.rect_size * 0.5;
    let radius = length(p);
    let max_r = max(length(u.rect_size * 0.5), 1.0);
    let norm_r = clamp(radius / max_r, 0.0, 1.0);
    var dir = u.time * speed * 6.2831853;
    if (u.pointer.x > -1000.0) {
        let pp = u.pointer - u.rect_size * 0.5;
        let pointer_angle = atan2(pp.y, pp.x);
        dir = mix(dir, pointer_angle, 0.75);
    }
    let angle = atan2(p.y, p.x);
    var diff = abs(atan2(sin(angle - dir), cos(angle - dir)));
    let cone = 1.0 - smoothstep(angle_width * 0.35, angle_width, diff);
    let core = exp(-pow(diff / max(angle_width * 0.18, 0.02), 2.0));
    let falloff = exp(-pow(norm_r / softness, 1.6));
    let beam = cone * falloff;
    let halo = exp(-pow(norm_r / (softness * 1.65), 2.0)) * 0.35;
    var col = bg;
    col += edge_col * halo * 0.55;
    col += edge_col * beam * 0.65;
    col += beam_col * beam * core * 0.85;
    col *= intensity;
    let center = exp(-pow(norm_r / 0.12, 2.0));
    col += beam_col * center * 0.25 * intensity;
    return vec4<f32>(clamp(col, vec3<f32>(0.0), vec3<f32>(1.0)), 1.0);
}
