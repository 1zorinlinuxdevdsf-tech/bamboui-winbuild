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

fn wave_height(x: f32, phase: f32, freq: f32, amp: f32) -> f32 {
    return 0.5 + amp * sin(x * freq + phase) + amp * 0.45 * sin(x * freq * 2.13 - phase * 1.4);
}

@fragment
fn fs_main(in: VSOut) -> @location(0) vec4<f32> {
    let speed = u.params[0].x;
    let frequency = u.params[0].y;
    let amplitude = u.params[0].z;
    let line_width = u.params[0].w;
    let ca = u.params[1].rgb;
    let cb = u.params[2].rgb;
    let cc = u.params[3].rgb;
    let bg = u.params[4].rgb;
    let aspect = u.rect_size.x / max(u.rect_size.y, 1.0);
    let x = in.uv.x * aspect * frequency;
    let t = u.time * speed;

    var col = bg;
    let levels = 3;
    for (var i = 0; i < levels; i = i + 1) {
        let fi = f32(i);
        let phase = t * (1.0 + fi * 0.17) + fi * 2.4;
        let h = wave_height(x, phase, 1.0, amplitude) + fi * 0.08 - 0.08;
        let d = abs(in.uv.y - (1.0 - h)) * u.rect_size.y;
        let crest = exp(-pow(d / max(line_width, 0.4), 2.0));
        let fill = smoothstep(0.0, 0.04, in.uv.y - (1.0 - h));
        let c = mix(ca, cb, fi / f32(levels - 1));
        col += c * crest * 0.85;
        col = mix(col, mix(col, c, 0.22), fill * 0.35);
        col += cc * pow(crest, 3.0) * 0.35;
    }
    let vignette = 1.0 - 0.35 * length(in.uv - vec2<f32>(0.5));
    return vec4<f32>(clamp(col * vignette, vec3<f32>(0.0), vec3<f32>(1.0)), 1.0);
}
