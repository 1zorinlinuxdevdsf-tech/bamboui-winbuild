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

#include <bamboo/scene3d/Mesh.hpp>

#include <cmath>
#include <cstdlib>
#include <map>
#include <sstream>

namespace bamboo::scene3d::mesh {

namespace {

void push_quad(MeshData& m, const Vec3& a, const Vec3& b, const Vec3& c, const Vec3& d,
               const Vec3& normal) {
    const uint32_t base = uint32_t(m.vertices.size());
    Vertex va; va.px = a.x; va.py = a.y; va.pz = a.z;
    va.nx = normal.x; va.ny = normal.y; va.nz = normal.z; va.u = 0; va.v = 1;
    Vertex vb = va; vb.px = b.x; vb.py = b.y; vb.pz = b.z; vb.u = 1; vb.v = 1;
    Vertex vc = va; vc.px = c.x; vc.py = c.y; vc.pz = c.z; vc.u = 1; vc.v = 0;
    Vertex vd = va; vd.px = d.x; vd.py = d.y; vd.pz = d.z; vd.u = 0; vd.v = 0;
    m.vertices.push_back(va);
    m.vertices.push_back(vb);
    m.vertices.push_back(vc);
    m.vertices.push_back(vd);
    m.indices.push_back(base + 0);
    m.indices.push_back(base + 1);
    m.indices.push_back(base + 2);
    m.indices.push_back(base + 0);
    m.indices.push_back(base + 2);
    m.indices.push_back(base + 3);
}

} // namespace

MeshData quad(float width, float height) {
    MeshData m;
    m.name = "quad";
    const float hw = width * 0.5f, hh = height * 0.5f;
    // View from +Z: CCW order is (-x,-y) -> (+x,-y) -> (+x,+y) -> (-x,+y).
    const uint32_t base = 0;
    Vertex v;
    v.nz = 1.0f;
    v.px = -hw; v.py = -hh; v.u = 0; v.v = 1; m.vertices.push_back(v);
    v.px = hw; v.py = -hh; v.u = 1; v.v = 1; m.vertices.push_back(v);
    v.px = hw; v.py = hh; v.u = 1; v.v = 0; m.vertices.push_back(v);
    v.px = -hw; v.py = hh; v.u = 0; v.v = 0; m.vertices.push_back(v);
    m.indices = {base + 0, base + 1, base + 2, base + 0, base + 2, base + 3};
    return m;
}

MeshData cube(float size) {
    MeshData m;
    m.name = "cube";
    const float h = size * 0.5f;
    // Ensure outward normals and CCW winding seen from outside.
    push_quad(m, {-h, -h, h}, {h, -h, h}, {h, h, h}, {-h, h, h}, {0, 0, 1});     // +Z
    push_quad(m, {h, -h, -h}, {-h, -h, -h}, {-h, h, -h}, {h, h, -h}, {0, 0, -1}); // -Z
    push_quad(m, {h, -h, h}, {h, -h, -h}, {h, h, -h}, {h, h, h}, {1, 0, 0});     // +X
    push_quad(m, {-h, -h, -h}, {-h, -h, h}, {-h, h, h}, {-h, h, -h}, {-1, 0, 0}); // -X
    push_quad(m, {-h, h, h}, {h, h, h}, {h, h, -h}, {-h, h, -h}, {0, 1, 0});     // +Y
    push_quad(m, {-h, -h, -h}, {h, -h, -h}, {h, -h, h}, {-h, -h, h}, {0, -1, 0}); // -Y
    return m;
}

MeshData plane(float size, int segments) {
    MeshData m;
    m.name = "plane";
    const int seg = std::max(1, segments);
    const float half = size * 0.5f;
    for (int z = 0; z <= seg; ++z) {
        for (int x = 0; x <= seg; ++x) {
            Vertex v;
            const float u = float(x) / float(seg);
            const float w = float(z) / float(seg);
            v.px = (u * 2.0f - 1.0f) * half;
            v.py = 0.0f;
            v.pz = (w * 2.0f - 1.0f) * half;
            v.nx = 0.0f; v.ny = 1.0f; v.nz = 0.0f;
            v.u = u; v.v = w;
            m.vertices.push_back(v);
        }
    }
    const int stride = seg + 1;
    for (int z = 0; z < seg; ++z) {
        for (int x = 0; x < seg; ++x) {
            const uint32_t a = uint32_t(z * stride + x);
            const uint32_t b = uint32_t(z * stride + x + 1);
            const uint32_t c = uint32_t((z + 1) * stride + x + 1);
            const uint32_t d = uint32_t((z + 1) * stride + x);
            // Up-facing (+Y) CCW seen from above: a (z,x), d (z+1,x), c, b? Use
            // cross((d-a),(b-a)) = (0,0,+) x (+,0,0) = (0,+,0)... check:
            // a=(0,0,0), b=(1,0,0), c=(1,0,1), d=(0,0,1).
            // tri a,b,c: (b-a)=(1,0,0), (c-a)=(1,0,1), cross=(0,-1,0) -> down.
            // so use a,c,b and a,d,c for +Y.
            m.indices.push_back(a); m.indices.push_back(c); m.indices.push_back(b);
            m.indices.push_back(a); m.indices.push_back(d); m.indices.push_back(c);
        }
    }
    return m;
}

MeshData sphere(float radius, int segments, int rings) {
    MeshData m;
    m.name = "sphere";
    const int seg = std::max(3, segments);
    const int ring = std::max(2, rings);
    for (int y = 0; y <= ring; ++y) {
        const float v = float(y) / float(ring);
        const float theta = v * kPi;
        const float sin_t = std::sin(theta);
        const float cos_t = std::cos(theta);
        for (int x = 0; x <= seg; ++x) {
            const float u = float(x) / float(seg);
            const float phi = u * 2.0f * kPi;
            const float nx = sin_t * std::cos(phi);
            const float ny = cos_t;
            const float nz = sin_t * std::sin(phi);
            Vertex vert;
            vert.px = nx * radius; vert.py = ny * radius; vert.pz = nz * radius;
            vert.nx = nx; vert.ny = ny; vert.nz = nz;
            vert.u = u; vert.v = v;
            m.vertices.push_back(vert);
        }
    }
    const int stride = seg + 1;
    for (int y = 0; y < ring; ++y) {
        for (int x = 0; x < seg; ++x) {
            const uint32_t a = uint32_t(y * stride + x);
            const uint32_t b = uint32_t(y * stride + x + 1);
            const uint32_t c = uint32_t((y + 1) * stride + x + 1);
            const uint32_t d = uint32_t((y + 1) * stride + x);
            m.indices.push_back(a); m.indices.push_back(b); m.indices.push_back(c);
            m.indices.push_back(a); m.indices.push_back(c); m.indices.push_back(d);
        }
    }
    return m;
}

MeshData grid(float size, int cells, float thickness) {
    MeshData m;
    m.name = "grid";
    const float half = size * 0.5f;
    const float t = std::max(0.001f, thickness);
    const int n = std::max(1, cells);
    auto add_line = [&](Vec3 a, Vec3 b, float width) {
        const Vec3 dir = (b - a).normalized();
        const Vec3 side{dir.z, 0.0f, -dir.x};
        const Vec3 o = side * (width * 0.5f);
        // Slightly above y=0 to avoid z-fighting with a plane at ground.
        a = a + Vec3{0.0f, 0.002f, 0.0f};
        b = b + Vec3{0.0f, 0.002f, 0.0f};
        const Vec3 n{0.0f, 1.0f, 0.0f};
        push_quad(m, a - o, b - o, b + o, a + o, n);
    };
    for (int i = 0; i <= n; ++i) {
        const float p = -half + float(i) / float(n) * size;
        add_line({p, 0.0f, -half}, {p, 0.0f, half}, t);
        add_line({-half, 0.0f, p}, {half, 0.0f, p}, t);
    }
    return m;
}

std::optional<MeshData> from_obj(std::string_view text, std::string* error) {
    std::vector<Vec3> positions;
    std::vector<Vec3> normals;
    std::vector<Vec2> uvs;
    struct RawCorner {
        int v = 0, vt = -1, vn = -1;
    };
    std::vector<std::vector<RawCorner>> faces;
    std::istringstream stream{std::string(text)};
    std::string line;
    int line_no = 0;
    while (std::getline(stream, line)) {
        ++line_no;
        const size_t hash = line.find('#');
        if (hash != std::string::npos) line.resize(hash);
        std::istringstream ls(line);
        std::string tag;
        if (!(ls >> tag)) continue;
        if (tag == "v") {
            Vec3 v;
            if (!(ls >> v.x >> v.y >> v.z)) {
                if (error) *error = "OBJ line " + std::to_string(line_no) + ": invalid vertex";
                return std::nullopt;
            }
            positions.push_back(v);
        } else if (tag == "vt") {
            Vec2 v;
            if (!(ls >> v.x >> v.y)) v = {0.0f, 0.0f};
            uvs.push_back(v);
        } else if (tag == "vn") {
            Vec3 n;
            if (!(ls >> n.x >> n.y >> n.z)) {
                if (error) *error = "OBJ line " + std::to_string(line_no) + ": invalid normal";
                return std::nullopt;
            }
            normals.push_back(n);
        } else if (tag == "f") {
            std::vector<RawCorner> face;
            std::string token;
            while (ls >> token) {
                RawCorner c;
                int part = 0;
                std::string value;
                std::istringstream ts(token);
                while (std::getline(ts, value, '/')) {
                    const int idx = value.empty() ? 0 : std::atoi(value.c_str());
                    auto resolve = [&](int raw, size_t count) -> int {
                        if (raw > 0) return raw - 1;
                        if (raw < 0) return int(count) + raw;
                        return -1;
                    };
                    if (part == 0) c.v = resolve(idx, positions.size());
                    else if (part == 1) c.vt = resolve(idx, uvs.size());
                    else if (part == 2) c.vn = resolve(idx, normals.size());
                    ++part;
                }
                if (c.v < 0 || c.v >= int(positions.size())) {
                    if (error) *error = "OBJ line " + std::to_string(line_no) + ": bad face index";
                    return std::nullopt;
                }
                face.push_back(c);
            }
            if (face.size() >= 3) faces.push_back(std::move(face));
        }
    }
    if (faces.empty()) {
        if (error) *error = "OBJ: no faces found";
        return std::nullopt;
    }
    MeshData mesh;
    mesh.name = "obj";
    for (const auto& face : faces) {
        for (size_t i = 1; i + 1 < face.size(); ++i) {
            const RawCorner tri[3] = {face[0], face[i], face[i + 1]};
            Vec3 face_normal{0, 0, 0};
            if (tri[0].vn < 0 || tri[1].vn < 0 || tri[2].vn < 0) {
                const Vec3 p0 = positions[size_t(tri[0].v)];
                const Vec3 p1 = positions[size_t(tri[1].v)];
                const Vec3 p2 = positions[size_t(tri[2].v)];
                face_normal = cross(p1 - p0, p2 - p0).normalized();
            }
            const uint32_t base = uint32_t(mesh.vertices.size());
            for (const RawCorner& c : tri) {
                const Vec3 p = positions[size_t(c.v)];
                Vertex vert;
                vert.px = p.x; vert.py = p.y; vert.pz = p.z;
                if (c.vn >= 0 && c.vn < int(normals.size())) {
                    const Vec3& n = normals[size_t(c.vn)];
                    vert.nx = n.x; vert.ny = n.y; vert.nz = n.z;
                } else {
                    vert.nx = face_normal.x; vert.ny = face_normal.y; vert.nz = face_normal.z;
                }
                if (c.vt >= 0 && c.vt < int(uvs.size())) {
                    vert.u = uvs[size_t(c.vt)].x;
                    vert.v = uvs[size_t(c.vt)].y;
                }
                mesh.vertices.push_back(vert);
            }
            mesh.indices.push_back(base);
            mesh.indices.push_back(base + 1);
            mesh.indices.push_back(base + 2);
        }
    }
    if (!mesh.valid()) {
        if (error) *error = "OBJ: produced an empty mesh";
        return std::nullopt;
    }
    return mesh;
}

std::shared_ptr<const MeshData> primitive(std::string_view name) {
    static const std::shared_ptr<const MeshData> kQuad =
        std::make_shared<MeshData>(quad(1.0f, 1.0f));
    static const std::shared_ptr<const MeshData> kCube =
        std::make_shared<MeshData>(cube(1.0f));
    static const std::shared_ptr<const MeshData> kPlane =
        std::make_shared<MeshData>(plane(2.0f, 1));
    static const std::shared_ptr<const MeshData> kSphere =
        std::make_shared<MeshData>(sphere(1.0f, 28, 18));
    static const std::shared_ptr<const MeshData> kGrid =
        std::make_shared<MeshData>(grid(2.0f, 8, 0.025f));
    if (name == "quad") return kQuad;
    if (name == "cube") return kCube;
    if (name == "plane") return kPlane;
    if (name == "sphere") return kSphere;
    if (name == "grid") return kGrid;
    return nullptr;
}

} // namespace bamboo::scene3d::mesh
