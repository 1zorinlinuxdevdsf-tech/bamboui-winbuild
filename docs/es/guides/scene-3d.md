---
title: "Scene 3D y SceneRenderer"
group: guides
order: 173
summary: "Módulo 3D propio sobre bamboo::gpu: matrices, mallas procedurales/OBJ, cámara perspectiva/ortho, depth buffer, luces ambiente/direccional/puntual, materiales unlit/lit/custom WGSL, instancing opcional, escenas JSON y componente scene3d."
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

> 🌐 [Read in English](../../en/guides/scene-3d.md)

# Scene 3D

`include/bamboo/scene3d/` + `src/scene3d/` implementan un renderizador 3D mínimo pero real sobre la capa pública `bamboo::gpu`, integrado en la UI como nodo (`components/scene3d/`).

## Módulos

| Archivo | Contenido |
| --- | --- |
| `Math3D.hpp` | `Vec2/Vec3/Vec4`, `Mat4` column-major (lista para WGSL `mat4x4<f32>`), translate/scale/rotate_x/y/z/euler, `perspective`, `orthographic`, `look_at`, `normal_matrix` (inversa transpuesta 3×3), `project_point`. |
| `Mesh.hpp` | `Vertex { pos, normal, uv }`, `MeshData`, primitivas `quad`, `cube`, `plane`, `sphere`, `grid` y parser OBJ (`v/vt/vn/f`, quads/polígonos en abanico, índices negativos, normales generadas). |
| `Scene3D.hpp` | `Camera` (perspectiva/ortho, view/projection), `Light` (direccional/puntual), `Material` (Unlit/Lit/Custom con `fragment_wgsl`), `SceneObject` (position/rotation/spin/scale/params/instances), `Scene3D`. |
| `SceneRenderer.hpp` | Renderer de bajo nivel (también "Canvas3D"): `render(device, offscreen_target, scene, time, error)` usando buffers, depth, `PipelineCache` y bind groups de `bamboo::gpu`. |
| `SceneLibrary.hpp` | Carga/validación de `scenes/*.json` embebidos por CMake y hot reload desde disco. |

## Mallas y cámara

```cpp
auto mesh = std::make_shared<bamboo::scene3d::MeshData>(
    bamboo::scene3d::mesh::sphere(1.0f, 24, 16));
auto obj = bamboo::scene3d::mesh::from_obj(obj_text, &error); // optional
```

`Camera::projection_matrix(aspect)` devuelve la matriz de proyección; `Camera::view()` usa `look_at(position, target, up)`. `SceneObject::model_matrix(time)` compone `T * R_y * R_x * R_z * S` donde `rotation` está en grados y `spin` en grados/segundo; `normal_matrix()` corrige escalas no uniformes.

## Luces y materiales

El shader estándar (`shaders/scene3d/scene3d.wgsl`) declara:

- `@group(0) @binding(0)` uniform `SceneGlobals` (512 bytes): `view_proj`, `camera_pos`, `viewport` (w, h, time, scale), `ambient`, `light_count`, `lights[8]` (direccional: dirección normalizada en `position_or_dir.xyz` con `w=0`; puntual: posición con `w=1`, rango en `params.x`, atenuación 1/(1+d²/rango²) + smoothstep).
- `@group(0) @binding(1)` storage read-only `array<ObjectData>` (176 bytes por instancia): `model` y `normal_matrix` (mat4), `color`, `params` (metallic, roughness, emissive, unlit flag), `params2` (4 floats libres del objeto).

Materiales:

- `Unlit`: color plano (`fs_unlit`).
- `Lit` (`fs_lit`): ambiente + difuso + especular Blinn-Phong con shininess derivada de roughness, modulado por metallic, más un pequeño fresnel y emisivo. PBR-lite honesto, sin mapas ni IBL.
- `Custom`: el campo `Material::fragment_wgsl` se concatena al preludio estándar y debe definir `@fragment fn fs_main(in: VSOut) -> @location(0) vec4<f32>`; puede llamar a `fs_lit(in)`/`fs_unlit(in)` y usar `scene`, `objects`, `in.world_pos`, `in.world_normal`, `in.uv`. Un WGSL inválido se reporta con diagnósticos y se pinta el placeholder de error en el nodo.

## Render offscreen con profundidad e instancing

`SceneRenderer::render()` exige un `gpu::OffscreenTarget` `RGBA8Unorm` con `with_depth=true` (`Depth32Float`). El pipeline usa `depthCompare=Less`, `depthWrite=true`, `CullMode::Back`, topología triángulos y vertex layout `float3 pos | float3 normal | float2 uv` (stride 32). Cada objeto se dibuja con `DrawIndexed(index_count, instance_count, 0, base_vertex, first_instance)`; las `SceneObject::instances` se expanden a ranuras consecutivas del storage de objetos y se dibujan en **una** llamada instanciada (`instance_count = instances.size()`, `first_instance = slot`), con `@builtin(instance_index)` indexando `objects`.

El offscreen se compone en la UI por el mismo camino que las shader surfaces (barrera `CustomSurface`, `shaders/surface.wgsl`): respeta opacidad, transform 2D/3D, clip, radios y `clip_path`; daño local por firma de escena + tick `paint_hz`; culling por `node_paint_visible`/`paint`; `time_offset` y pausa. Sin `background` en la escena el render es transparente fuera de la geometría (no pinta un color de fondo implícito).

## Formato `scenes/<id>.json`

Campos validados en CMake y runtime: `id` (= fichero), `schema=1`, `name`, `description`, `resolution_scale`, `paint_hz`, `background` (hex opcional; si se omite, `Scene3D::background` es `colors::transparent` y el target se limpia con alfa 0 para que se vea la superficie UI detrás del nodo), `camera {projection, fov, ortho_height, position, target, up, near, far}`, `ambient {color, intensity}`, `lights [{type, direction|position, color, intensity, range}]`, `objects [{name, mesh (quad|cube|plane|sphere|grid), position, rotation, spin, scale, params[4], material {kind unlit|lit|custom, color, metallic, roughness, emissive, fragment_wgsl}, instances [{position, rotation, scale}]}]`.

Presets incluidos: `demo_cube` (cubo+plano+esfera con direccional y puntual) y `demo_custom` (esfera con fragment WGSL iridiscente y plano unlit).

## Componente `scene3d`

Props: `preset`, `width`, `height`, `radius`, `opacity`, `resolution_scale` (`<0` usa el manifiesto), `paint_hz`, `paused`, `time_offset`. API tipada en `include/bamboo/components/scene3d/Scene3DApi.hpp`:

```cpp
scene3d::Scene3DProps sp;
sp.preset = "demo_cube";
sp.width = 360; sp.height = 200;
Element el = scene3d::build(sp);
// Escena propia:
scene3d::Scene3D mine; // mallas, luces, cámara…
scene3d::attach(el, std::make_shared<scene3d::Scene3D>(mine));
```

## Pruebas y ejemplo

`tests/scene3d_test.cpp` (`ctest -R scene3d`) cubre matrices/proyección, primitivas, OBJ, escena/validaciones, componente y render GPU real (demo_cube, material custom e instancing) con readback. `examples/gpu_showcase` muestra ambos presets con captura.

## Límites honestos

- Un solo pase de color+depth, máximo 8 luces (las extra se ignoran), sin sombras, sin skybox/IBL, sin mapas de textura y sin animación esqueletal.
- `CullMode::Back` asume winding CCW de las primitivas/OBJ; mallas OBJ con winding invertido pueden requerir reordenar caras.
- Las luces puntuales no proyectan sombras y el shader no hace PBR energéticamente exacto.
- El render 3D se envía en su propio command buffer antes de que el renderer principal haga submit del frame; el orden en la cola GPU garantiza que el composite lea el target ya escrito.
