// BamboUI · backdrop mip chain
// One 2x downsample per pass: each texel of level i is the bilinear read of
// the 2x2 block it covers in level i-1 (the sampler is linear, the read lands
// on the shared corner). Run for every level an effect needs, scissored to
// the copied region, this gives effects a real textureLod over the backdrop.

@group(0) @binding(0) var src: texture_2d<f32>;
@group(0) @binding(1) var samp: sampler;

@vertex
fn vs_mip(@builtin(vertex_index) i: u32) -> @builtin(position) vec4<f32> {
    // Fullscreen triangle: (-1,-1), (3,-1), (-1,3).
    let p = vec2<f32>(f32((i << 1u) & 2u), f32(i & 2u));
    return vec4<f32>(p * 2.0 - 1.0, 0.0, 1.0);
}

@fragment
fn fs_mip(@builtin(position) pos: vec4<f32>) -> @location(0) vec4<f32> {
    let dst = vec2<f32>(textureDimensions(src)) * 0.5;
    return textureSampleLevel(src, samp, pos.xy / dst, 0.0);
}
