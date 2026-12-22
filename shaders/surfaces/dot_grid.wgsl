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
    let cell = max(u.params[0].x, 4.0);
    let radius = u.params[0].y;
    let speed = u.params[0].z;
    let pointer_radius = u.params[0].w;
    let dot_col = u.params[1].rgb;
    let glow_col = u.params[2].rgb;
    let bg = u.params[3].rgb;

    let aspect = u.rect_size.x / max(u.rect_size.y, 1.0);
    let p = in.local;
    let grid = (floor(p / cell) + 0.5) * cell;
    let dist_dot = length(p - grid);
    let pulse = 0.65 + 0.35 * sin(u.time * speed * 2.0 + grid.x * 0.045 + grid.y * 0.03);
    let aa = max(0.75, u.scale * 0.5);
    let dot = 1.0 - smoothstep(radius * u.scale - aa, radius * u.scale + aa, dist_dot);
    var col = bg;

    var glow = 0.0;
    if (u.pointer.x > -1000.0 && pointer_radius > 0.0) {
        let d = length(p - u.pointer);
        glow = exp(-pow(d / pointer_radius, 2.0));
        col += glow_col * glow * 0.16;
    }
    let c = mix(dot_col, glow_col, clamp(glow * 1.4, 0.0, 1.0));
    col = mix(col, c * (0.55 + 0.45 * pulse), dot * (0.55 + 0.45 * pulse + glow * 0.6));
    let center_glow = exp(-pow(length(p - grid) / max(cell * 0.45, 1.0), 2.0)) * 0.08;
    col += c * center_glow * (0.6 + glow);
    let vig = 1.0 - 0.28 * length(in.uv - vec2<f32>(0.5));
    return vec4<f32>(clamp(col * vig, vec3<f32>(0.0), vec3<f32>(1.0)), 1.0);
}
