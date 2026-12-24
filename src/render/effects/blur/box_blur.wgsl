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

// BamboUI · box blur for the backdrop experiment
// Running-sum box blur in a compute shader: a workgroup of 64 threads owns a
// 64px segment of a line, loads the halo into shared memory, builds a prefix
// sum and writes the window sums. Three of these per axis approximate a
// gaussian exactly like Skia's CPU path.
//
// Not wired into the renderer yet: the measured blur cost with the per-frame
// cache is already ~0.2 ms/frame, so this only pays off while the backdrop
// changes every frame. Kept validated (tint) for that experiment.

struct BoxParams {
    radius: f32,
    width: f32,
    height: f32,
    _pad: f32,
};

@group(0) @binding(0) var<uniform> box: BoxParams;
@group(0) @binding(1) var src: texture_2d<f32>;
@group(0) @binding(2) var dst: texture_storage_2d<rgba8unorm, write>;

const SEGMENT: u32 = 64u;
const MAX_HALO: u32 = 64u; // radius capped at 32

var<workgroup> tile: array<vec4<f32>, SEGMENT + MAX_HALO>;
var<workgroup> prefix: array<vec4<f32>, SEGMENT + MAX_HALO + 1u>;

@compute @workgroup_size(64, 1u)
fn cs_h(@builtin(global_invocation_id) gid: vec3<u32>,
         @builtin(local_invocation_id) lid: vec3<u32>) {
    let radius = i32(box.radius);
    let halo = u32(radius) * 2u;
    let tile_len = SEGMENT + halo;
    let local = lid.x;
    let segment_start = gid.x - (gid.x % SEGMENT);
    let size = u32(box.width);

    for (var i = local; i < tile_len; i = i + SEGMENT) {
        let x = clamp(i32(segment_start + i) - radius, 0, i32(size) - 1);
        tile[i] = textureLoad(src, vec2<i32>(x, i32(gid.y)), 0);
    }
    workgroupBarrier();

    // One thread builds the prefix sum: tile_len <= 128 adds, and a parallel
    // scan would need double buffering to avoid read-after-write races.
    if (local == 0u) {
        prefix[0u] = vec4<f32>(0.0);
        for (var i = 0u; i < tile_len; i = i + 1u) {
            prefix[i + 1u] = prefix[i] + tile[i];
        }
    }
    workgroupBarrier();

    if (gid.x < size) {
        let sum = prefix[local + halo + 1u] - prefix[local];
        textureStore(dst, vec2<i32>(i32(gid.x), i32(gid.y)), sum / f32(halo + 1u));
    }
}

@compute @workgroup_size(1u, 64)
fn cs_v(@builtin(global_invocation_id) gid: vec3<u32>,
         @builtin(local_invocation_id) lid: vec3<u32>) {
    let radius = i32(box.radius);
    let halo = u32(radius) * 2u;
    let tile_len = SEGMENT + halo;
    let local = lid.y;
    let segment_start = gid.y - (gid.y % SEGMENT);
    let size = u32(box.height);

    for (var i = local; i < tile_len; i = i + SEGMENT) {
        let y = clamp(i32(segment_start + i) - radius, 0, i32(size) - 1);
        tile[i] = textureLoad(src, vec2<i32>(i32(gid.x), y), 0);
    }
    workgroupBarrier();

    if (local == 0u) {
        prefix[0u] = vec4<f32>(0.0);
        for (var i = 0u; i < tile_len; i = i + 1u) {
            prefix[i + 1u] = prefix[i] + tile[i];
        }
    }
    workgroupBarrier();

    if (gid.y < size) {
        let sum = prefix[local + halo + 1u] - prefix[local];
        textureStore(dst, vec2<i32>(i32(gid.x), i32(gid.y)), sum / f32(halo + 1u));
    }
}
