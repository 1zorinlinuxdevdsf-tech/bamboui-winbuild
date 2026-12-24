---
title: "Scene 3D and SceneRenderer"
group: guides
order: 173
summary: "Own 3D module on bamboo::gpu: matrices, procedural/OBJ meshes, perspective/ortho camera, depth buffer, ambient/directional/point lights, unlit/lit/custom WGSL materials, optional instancing, JSON scenes, and scene3d component."
---

<!--
  Copyright 2026 BamboUI Contributors

  Licensed under the Apache License, Version 2.0 (the "License");
  you may not use this file except in compliance with the License.
  You may obtain a copy of the License at

      http://www.apache.org/licenses/LICENSE-2.0

  Unless required by applicable law or agreed to in writing, software
  distributed under the License is distributed on an "AS IS" BASIS,
  WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
  See the License for the specific language governing permissions and
  limitations under the License.

  SPDX-License-Identifier: Apache-2.0
-->

> 🌐 [Leer en español](../../es/guides/scene-3d.md)

# Scene 3D

`include/bamboo/scene3d/` + `src/scene3d/` implement a minimal but real 3D renderer on the public `bamboo::gpu` layer, integrated into the UI as a node (`components/scene3d/`).

## Modules

| File | Contents |
| --- | --- |
| `Math3D.hpp` | `Vec2/Vec3/Vec4`, column-major `Mat4` (ready for WGSL `mat4x4<f32>`), translate/scale/rotate_x/y/z/euler, `perspective`, `orthographic`, `look_at`, `normal_matrix` (transposed-inverse 3×3), `project_point`. |
| `Mesh.hpp` | `Vertex { pos, normal, uv }`, `MeshData`, `quad`, `cube`, `plane`, `sphere`, `grid` primitives, and OBJ parser (`v/vt/vn/f`, quads/polygons fanned, negative indices, generated normals). |
| `Scene3D.hpp` | `Camera` (perspective/ortho, view/projection), `Light` (directional/point), `Material` (Unlit/Lit/Custom with `fragment_wgsl`), `SceneObject` (position/rotation/spin/scale/params/instances), `Scene3D`. |
| `SceneRenderer.hpp` | Low-level renderer (also "Canvas3D"): `render(device, offscreen_target, scene, time, error)` using buffers, depth, `PipelineCache`, and bind groups from `bamboo::gpu`. |
| `SceneLibrary.hpp` | Loading/validation of `scenes/*.json` embedded by CMake and hot reload from disk. |

## Meshes and camera

```cpp
auto mesh = std::make_shared<bamboo::scene3d::MeshData>(
    bamboo::scene3d::mesh::sphere(1.0f, 24, 16));
auto obj = bamboo::scene3d::mesh::from_obj(obj_text, &error); // optional
```

`Camera::projection_matrix(aspect)` returns the projection matrix; `Camera::view()` uses `look_at(position, target, up)`. `SceneObject::model_matrix(time)` composes `T * R_y * R_x * R_z * S` where `rotation` is in degrees and `spin` in degrees/second; `normal_matrix()` corrects non-uniform scales.

## Lights and materials

The standard shader (`shaders/scene3d/scene3d.wgsl`) declares:

- `@group(0) @binding(0)` uniform `SceneGlobals` (512 bytes): `view_proj`, `camera_pos`, `viewport` (w, h, time, scale), `ambient`, `light_count`, `lights[8]` (directional: normalized direction in `position_or_dir.xyz` with `w=0`; point: position with `w=1`, range in `params.x`, attenuation 1/(1+d²/range²) + smoothstep).
- `@group(0) @binding(1)` read-only storage `array<ObjectData>` (176 bytes per instance): `model` and `normal_matrix` (mat4), `color`, `params` (metallic, roughness, emissive, unlit flag), `params2` (4 free object floats).

Materials:

- `Unlit`: flat color (`fs_unlit`).
- `Lit` (`fs_lit`): ambient + diffuse + Blinn-Phong specular with shininess derived from roughness, modulated by metallic, plus a small fresnel and emissive. Honest PBR-lite, no maps or IBL.
- `Custom`: `Material::fragment_wgsl` is concatenated to the standard prelude and must define `@fragment fn fs_main(in: VSOut) -> @location(0) vec4<f32>`; it can call `fs_lit(in)`/`fs_unlit(in)` and use `scene`, `objects`, `in.world_pos`, `in.world_normal`, `in.uv`. Invalid WGSL is reported with diagnostics and the node paints the error placeholder.

## Offscreen rendering with depth and instancing

`SceneRenderer::render()` requires an `RGBA8Unorm` `gpu::OffscreenTarget` with `with_depth=true` (`Depth32Float`). The pipeline uses `depthCompare=Less`, `depthWrite=true`, `CullMode::Back`, triangle topology, and vertex layout `float3 pos | float3 normal | float2 uv` (stride 32). Each object draws with `DrawIndexed(index_count, instance_count, 0, base_vertex, first_instance)`; `SceneObject::instances` expand to consecutive object storage slots and draw in **one** instanced call (`instance_count = instances.size()`, `first_instance = slot`), with `@builtin(instance_index)` indexing `objects`.

The offscreen is composited into the UI through the same path as shader surfaces (`CustomSurface` barrier, `shaders/surface.wgsl`): respects opacity, 2D/3D transform, clip, radii, and `clip_path`; local damage by scene signature + `paint_hz` tick; culling by `node_paint_visible`/`paint`; `time_offset` and pause. Without `background` in the scene the render is transparent outside geometry (does not paint an implicit background color).

## `scenes/<id>.json` format

Fields validated in CMake and runtime: `id` (= file), `schema=1`, `name`, `description`, `resolution_scale`, `paint_hz`, `background` (optional hex; if omitted, `Scene3D::background` is `colors::transparent` and the target is cleared with alpha 0 so the UI surface behind the node shows), `camera {projection, fov, ortho_height, position, target, up, near, far}`, `ambient {color, intensity}`, `lights [{type, direction|position, color, intensity, range}]`, `objects [{name, mesh (quad|cube|plane|sphere|grid), position, rotation, spin, scale, params[4], material {kind unlit|lit|custom, color, metallic, roughness, emissive, fragment_wgsl}, instances [{position, rotation, scale}]}]`.

Included presets: `demo_cube` (cube+plane+sphere with directional and point lights) and `demo_custom` (sphere with iridescent WGSL fragment and unlit plane).

## `scene3d` component

Props: `preset`, `width`, `height`, `radius`, `opacity`, `resolution_scale` (`<0` uses the manifest), `paint_hz`, `paused`, `time_offset`. Typed API in `include/bamboo/components/scene3d/Scene3DApi.hpp`:

```cpp
scene3d::Scene3DProps sp;
sp.preset = "demo_cube";
sp.width = 360; sp.height = 200;
Element el = scene3d::build(sp);
// Escena propia:
scene3d::Scene3D mine; // mallas, luces, cámara…
scene3d::attach(el, std::make_shared<scene3d::Scene3D>(mine));
```

## Tests and example

`tests/scene3d_test.cpp` (`ctest -R scene3d`) covers matrices/projection, primitives, OBJ, scene/validations, component, and real GPU render (demo_cube, custom material, and instancing) with readback. `examples/gpu_showcase` shows both presets with capture.

## Honest limits

- A single color+depth pass, at most 8 lights (extra ones are ignored), no shadows, no skybox/IBL, no texture maps, and no skeletal animation.
- `CullMode::Back` assumes CCW winding of primitives/OBJ; OBJ meshes with inverted winding may need face reordering.
- Point lights do not cast shadows and the shader does not do energy-exact PBR.
- The 3D render is submitted in its own command buffer before the main renderer submits the frame; GPU queue order guarantees the composite reads the already written target.
