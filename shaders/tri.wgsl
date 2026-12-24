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

// BamboUI · flat coloured-triangle pipeline used for tessellated polygons
// (selection blobs, rounded polygons). One vertex = position + colour + edgeMask.
// edgeMask (per vertex, same for all three vertices of a triangle) marks which
// of the triangle's three edges are on the polygon boundary (1.0) vs shared
// internal edges (0.0). Antialiasing is applied only on boundary edges, so
// tessellation seams never show up as dark lines.

struct Globals { resolution: vec2<f32>, _pad: vec2<f32>, };

@group(0) @binding(0) var<uniform> globals: Globals;

struct VSIn {
    @location(0) position: vec2<f32>,
    @location(1) color: vec4<f32>,
    @location(2) edgeMask: vec3<f32>,
};

struct VSOut {
    @builtin(position) position: vec4<f32>,
    @location(0) color: vec4<f32>,
    @location(1) barycentric: vec3<f32>,
    @location(2) edgeMask: vec3<f32>,
};

@vertex
fn vs_main(in: VSIn, @builtin(vertex_index) vi: u32) -> VSOut {
    var out: VSOut;
    out.position = vec4<f32>(
        (in.position.x / globals.resolution.x) * 2.0 - 1.0,
        1.0 - (in.position.y / globals.resolution.y) * 2.0,
        0.0, 1.0);
    out.color = in.color;
    let r = vi % 3u;
    if (r == 0u) { out.barycentric = vec3<f32>(1.0, 0.0, 0.0); }
    else if (r == 1u) { out.barycentric = vec3<f32>(0.0, 1.0, 0.0); }
    else { out.barycentric = vec3<f32>(0.0, 0.0, 1.0); }
    out.edgeMask = in.edgeMask;
    return out;
}

@fragment
fn fs_main(in: VSOut) -> @location(0) vec4<f32> {
    // Antialias only boundary edges: internal edges keep full alpha (no seam).
    let b = in.barycentric;
    let fw = fwidth(b);
    let aa = smoothstep(vec3<f32>(0.0), max(fw * 1.2, vec3<f32>(1e-4)), b);
    // For internal edges (edgeMask 0), treat that edge's factor as 1.0.
    let m = in.edgeMask;
    let f0 = select(1.0, aa.x, m.x > 0.5);
    let f1 = select(1.0, aa.y, m.y > 0.5);
    let f2 = select(1.0, aa.z, m.z > 0.5);
    let edge = min(f0, min(f1, f2));
    var c = in.color;
    c.a = c.a * edge;
    // The tri pipeline is premultiplied (One, OneMinusSrcAlpha): RGB must
    // shrink with the boundary coverage too, otherwise thin translucent
    // polygons (like curved 1px borders) render brighter than their token.
    c.rgb = c.rgb * edge;
    return c;
}