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

// Scene3D tests: math/matrices, procedural meshes, OBJ loader, camera, scene
// manifests, component integration and a real GPU offscreen render + readback.

#include <bamboo/components/scene3d/Scene3DApi.hpp>
#include <bamboo/core/frame.hpp>
#include <bamboo/gpu/Device.hpp>
#include <bamboo/scene3d/Math3D.hpp>
#include <bamboo/scene3d/Mesh.hpp>
#include <bamboo/scene3d/Scene3D.hpp>
#include <bamboo/scene3d/SceneLibrary.hpp>
#include <bamboo/scene3d/SceneRenderer.hpp>

#include <cmath>
#include <cstdio>
#include <string>

namespace {
int g_failures = 0;
void check(bool ok, const char* what) {
    if (!ok) {
        ++g_failures;
        std::printf("FAIL: %s\n", what);
    }
}
bool near(float a, float b, float eps = 1e-3f) { return std::fabs(a - b) <= eps; }
bool near3(const bamboo::scene3d::Vec3& a, const bamboo::scene3d::Vec3& b,
           float eps = 1e-3f) {
    return near(a.x, b.x, eps) && near(a.y, b.y, eps) && near(a.z, b.z, eps);
}
} // namespace

int main() {
    using namespace bamboo;
    using namespace bamboo::scene3d;

    // ── Math ───────────────────────────────────────────────────────────────
    scene3d::Mat4 id = scene3d::Mat4::identity();
    scene3d::Mat4 t = scene3d::Mat4::translation({1, 2, 3});
    Vec3 p = t.transform_point({4, 5, 6});
    check(near3(p, {5, 7, 9}), "translation matrix transforms a point");
    scene3d::Mat4 r = scene3d::Mat4::rotation_y(90.0f);
    Vec3 x = r.transform_point({1, 0, 0});
    check(near3(x, {0, 0, -1}, 1e-3f), "rotation_y(90) rotates +X to -Z");
    scene3d::Mat4 s = scene3d::Mat4::scale({2, 3, 4});
    check(near3(s.transform_point({1, 1, 1}), {2, 3, 4}), "scale matrix");
    scene3d::Mat4 combined = t * r * s;
    check(!combined.approximately_equal(id), "composed matrix differs from identity");
    // Normal matrix handles non-uniform scale (inverse transpose of upper 3x3).
    scene3d::Mat4 nm = scene3d::Mat4::normal_matrix(scene3d::Mat4::scale({2, 1, 1}));
    Vec3 n = nm.transform_direction({1, 0, 0});
    check(near3(n, {0.5f, 0, 0}, 1e-3f), "normal matrix inverts non-uniform scale on x");

    scene3d::Mat4 proj = scene3d::Mat4::perspective(60.0f, 16.0f / 9.0f, 0.1f, 100.0f);
    const float f = 1.0f / std::tan(60.0f * kDegToRad * 0.5f);
    check(near(proj.m[5], f, 1e-3f) && near(proj.m[11], -1.0f),
          "perspective matrix layout (column-major WGSL)");
    scene3d::Mat4 view = scene3d::Mat4::look_at({0, 0, 5}, {0, 0, 0}, {0, 1, 0});
    Vec3 origin_view = view.transform_point({0, 0, 0});
    check(origin_view.z < -4.9f && near(origin_view.x, 0), "look_at puts target on -Z");
    float sx = 0, sy = 0, depth = 0;
    check(project_point(proj * view, {0, 0, 0}, 800, 600, &sx, &sy, &depth),
          "project center point");
    check(near(sx, 400.0f, 0.5f) && near(sy, 300.0f, 0.5f), "center projects to screen center");
    check(!project_point(proj * view, {0, 0, 10}, 800, 600, &sx, &sy),
          "point behind camera is rejected");
    scene3d::Mat4 ortho = scene3d::Mat4::orthographic(-2, 2, -2, 2, 0.1f, 100.0f);
    check(near(ortho.m[0], 0.5f) && near(ortho.m[5], 0.5f), "ortho matrix");

    // ── Meshes ─────────────────────────────────────────────────────────────
    MeshData quad = mesh::quad(2, 1);
    check(quad.valid() && quad.vertices.size() == 4 && quad.triangle_count() == 2,
          "quad mesh topology");
    MeshData cube = mesh::cube(1);
    check(cube.valid() && cube.vertices.size() == 24 && cube.triangle_count() == 12,
          "cube mesh has 6 quads / 12 triangles");
    MeshData plane = mesh::plane(2, 2);
    check(plane.valid() && plane.triangle_count() == 8, "subdivided plane triangles");
    MeshData sphere = mesh::sphere(1, 12, 8);
    check(sphere.valid() && sphere.triangle_count() == 12u * 8u * 2u, "sphere triangle count");
    for (const Vertex& v : sphere.vertices) {
        const float len = std::sqrt(v.nx * v.nx + v.ny * v.ny + v.nz * v.nz);
        if (!near(len, 1.0f, 1e-2f)) {
            check(false, "sphere normals are unit length");
            break;
        }
    }
    MeshData grid = mesh::grid(2, 4, 0.02f);
    check(grid.valid() && grid.triangle_count() > 0, "grid mesh valid");
    bool all_up = true;
    for (const Vertex& v : plane.vertices) if (!near(v.ny, 1.0f)) all_up = false;
    check(all_up, "plane normals point +Y");

    std::string obj_error;
    const char* obj = "v 0 0 0\nv 1 0 0\nv 1 1 0\nv 0 1 0\nvt 0 0\nvt 1 0\nvt 1 1\nvt 0 1\n"
                      "f 1/1 2/2 3/3 4/4\n";
    auto parsed_obj = mesh::from_obj(obj, &obj_error);
    check(parsed_obj && parsed_obj->valid() && parsed_obj->triangle_count() == 2,
          "OBJ quad triangulates to two triangles");
    if (parsed_obj) {
        check(near(parsed_obj->vertices[0].nz, 1.0f), "OBJ generates face normal");
    }
    auto bad_obj = mesh::from_obj("v 0 0 0\nf 1 2 3\n", &obj_error);
    check(!bad_obj && !obj_error.empty(), "invalid OBJ face index is rejected");

    // ── Scene model / library ──────────────────────────────────────────────
    SceneObject obj_unit;
    obj_unit.position = {1, 2, 3};
    obj_unit.spin = {0, 90, 0};
    scene3d::Mat4 m0 = obj_unit.model_matrix(0.0f);
    scene3d::Mat4 m1 = obj_unit.model_matrix(1.0f);
    check(!m0.approximately_equal(m1), "spin changes the model matrix over time");
    check(near3(m0.transform_point({0, 0, 0}), {1, 2, 3}), "model matrix applies translation");

    SceneLibrary& lib = library();
    lib.load();
    check(lib.size() >= 2, "two scene presets are embedded");
    const Scene3D* demo = lib.find("demo_cube");
    check(demo != nullptr, "demo_cube scene exists");
    if (demo) {
        check(demo->objects.size() == 3, "demo_cube has cube, plane and sphere");
        check(demo->lights.size() == 2, "demo_cube has directional + point lights");
        check(demo->camera.projection == Projection::Perspective, "camera projection parsed");
        check(demo->objects[0].mesh && demo->objects[0].material.kind == MaterialKind::Lit,
              "cube material parsed");
        check(demo->draw_instance_count() == 3, "draw instance count");
    }
    const Scene3D* custom = lib.find("demo_custom");
    check(custom != nullptr, "demo_custom scene exists");
    if (custom) {
        check(!custom->objects[0].material.fragment_wgsl.empty() &&
                  custom->objects[0].material.kind == MaterialKind::Custom,
              "custom fragment material parsed");
    }
    std::string error;
    auto no_bg = load_scene_json(
        R"({"id":"no_bg","schema":1,"name":"No bg","description":"d",
            "camera":{"projection":"perspective","position":[0,0,3],"target":[0,0,0]},
            "objects":[{"mesh":"quad","material":{"kind":"unlit"}}]})",
        &error);
    check(no_bg.has_value() && no_bg->background.a == 0 &&
              no_bg->background.r == 0 && no_bg->background.g == 0 &&
              no_bg->background.b == 0,
          "scene without background defaults to transparent");
    check(!load_scene_json(R"({"id":"x","schema":1,"name":"n","description":"d"})", &error),
          "scene without camera/objects rejected");
    check(!load_scene_json(R"({"id":"x","schema":1,"name":"n","description":"d",
        "camera":{"projection":"perspective","position":[0,0,1],"target":[0,0,0]},
        "objects":[{"mesh":"teapot","material":{"kind":"lit"}}]})", &error),
          "unknown mesh rejected");

    // ── Component integration ──────────────────────────────────────────────
    Frame frame;
    detail::set_frame(&frame);
    frame.begin(800.0f, 600.0f, 1);
    Scene3DProps props;
    props.preset = "demo_cube";
    props.width = 300.0f;
    props.height = 180.0f;
    props.radius = 10.0f;
    props.opacity = 0.9f;
    auto state = make_state(props, nullptr, &error);
    check(state && !state->failed(), "scene3d state builds");
    if (state) {
        const uint64_t s0 = state->content_signature(0.0);
        const uint64_t s1 = state->content_signature(0.05);
        check(s0 != s1, "animated scene signature changes with time tick");
    }
    auto missing = make_state(Scene3DProps{.preset = "missing"}, nullptr, &error);
    check(missing && missing->failed(), "unknown scene preset fails cleanly");
    Element el = build(props);
    const Node& node = detail::frame().node(el.id());
    check(node.style.width.value == 300.0f && node.style.height.value == 180.0f &&
              near(node.style.radius.tl, 10.0f),
          "scene3d element gets Style size/radius");
    check(node.custom_paint && node.custom_paint->kind() == CustomPaintKind::Scene3D,
          "Scene3D source attached to node");

    // ── GPU render + readback (all materials, depth) ───────────────────────
    std::string gpu_error;
    auto device = bamboo::gpu::Device::create_headless(bamboo::gpu::GpuLimits{}, &gpu_error);
    if (device && device->valid() && demo) {
        SceneRenderer renderer;
        gpu::OffscreenTarget target =
            device->create_offscreen_target(160, 100, gpu::TextureFormat::RGBA8Unorm, true);
        check(target.valid() && target.has_depth(), "scene offscreen target has depth");
        std::string render_error;
        const bool ok = renderer.render(*device, target, *demo, 0.0f, &render_error);
        if (!ok) {
            std::printf("FAIL: scene render: %s\n", render_error.c_str());
            ++g_failures;
        } else {
            std::vector<uint8_t> pixels = device->read_pixels(target.color_texture());
            check(pixels.size() == 160u * 100u * 4u, "scene readback size");
            if (pixels.size() == 160u * 100u * 4u) {
                // The lit cube/sphere differ from the dark clear background.
                int changed = 0;
                const uint8_t br = demo->background.r, bg = demo->background.g,
                              bb = demo->background.b;
                for (size_t i = 0; i < pixels.size(); i += 4) {
                    if (std::abs(int(pixels[i]) - int(br)) > 8 ||
                        std::abs(int(pixels[i + 1]) - int(bg)) > 8 ||
                        std::abs(int(pixels[i + 2]) - int(bb)) > 8) {
                        ++changed;
                    }
                }
                check(changed > 100, "scene render draws lit geometry over clear color");
            }
        }
        if (custom) {
            const bool ok_custom = renderer.render(*device, target, *custom, 0.25f, &render_error);
            if (!ok_custom) {
                std::printf("FAIL: custom material render: %s\n", render_error.c_str());
                ++g_failures;
            } else {
                check(true, "custom fragment material compiles and renders");
            }
        }
        if (no_bg) {
            const bool ok_no_bg = renderer.render(*device, target, *no_bg, 0.0f, &render_error);
            if (!ok_no_bg) {
                std::printf("FAIL: transparent scene render: %s\n", render_error.c_str());
                ++g_failures;
            } else {
                std::vector<uint8_t> pixels = device->read_pixels(target.color_texture());
                check(pixels.size() == 160u * 100u * 4u && pixels[3] == 0,
                      "scene without background leaves clear pixels transparent");
            }
        }
        // Instancing: two cube instances in one draw call.
        Scene3D inst_scene = *demo;
        inst_scene.objects.resize(1);
        inst_scene.objects[0].instances = {scene3d::Mat4::translation({-1.2f, 0, 0}),
                                           scene3d::Mat4::translation({1.2f, 0, 0})};
        check(inst_scene.draw_instance_count() == 2, "instances counted");
        check(renderer.render(*device, target, inst_scene, 0.0f, &render_error),
              "instanced draw renders");
    } else {
        std::printf("SKIP GPU scene render: %s\n", gpu_error.c_str());
    }

    detail::set_frame(nullptr);
    if (g_failures == 0) {
        std::printf("scene3d tests: all checks passed\n");
        return 0;
    }
    std::printf("scene3d tests: %d failure(s)\n", g_failures);
    return 1;
}
