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

#pragma once
// Small, self-contained 3D math for the Scene3D module. Mat4 is column-major
// (m[col * 4 + row]) so it uploads directly as a WGSL mat4x4<f32>.

#include <cmath>
#include <cstdint>

namespace bamboo::scene3d {

inline constexpr float kPi = 3.14159265358979323846f;
inline constexpr float kDegToRad = kPi / 180.0f;

struct Vec2 {
    float x = 0.0f, y = 0.0f;
};

struct Vec3 {
    float x = 0.0f, y = 0.0f, z = 0.0f;
    [[nodiscard]] Vec3 operator+(const Vec3& o) const { return {x + o.x, y + o.y, z + o.z}; }
    [[nodiscard]] Vec3 operator-(const Vec3& o) const { return {x - o.x, y - o.y, z - o.z}; }
    [[nodiscard]] Vec3 operator*(float s) const { return {x * s, y * s, z * s}; }
    [[nodiscard]] Vec3 operator/(float s) const {
        return s != 0.0f ? Vec3{x / s, y / s, z / s} : Vec3{};
    }
    [[nodiscard]] float length() const { return std::sqrt(x * x + y * y + z * z); }
    [[nodiscard]] Vec3 normalized() const {
        const float len = length();
        return len > 1e-8f ? Vec3{x / len, y / len, z / len} : Vec3{0, 0, 0};
    }
};

inline Vec3 operator*(float s, const Vec3& v) { return v * s; }
inline float dot(const Vec3& a, const Vec3& b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline Vec3 cross(const Vec3& a, const Vec3& b) {
    return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}

struct Vec4 {
    float x = 0.0f, y = 0.0f, z = 0.0f, w = 1.0f;
};

struct Mat4 {
    // Column-major: m[col * 4 + row].
    float m[16]{};

    [[nodiscard]] static Mat4 identity();
    [[nodiscard]] static Mat4 zero();
    [[nodiscard]] static Mat4 translation(const Vec3& t);
    [[nodiscard]] static Mat4 scale(const Vec3& s);
    [[nodiscard]] static Mat4 rotation_x(float degrees);
    [[nodiscard]] static Mat4 rotation_y(float degrees);
    [[nodiscard]] static Mat4 rotation_z(float degrees);
    [[nodiscard]] static Mat4 rotation_euler(float deg_x, float deg_y, float deg_z);
    [[nodiscard]] static Mat4 perspective(float fov_y_degrees, float aspect, float near_plane,
                                          float far_plane);
    [[nodiscard]] static Mat4 orthographic(float left, float right, float bottom, float top,
                                           float near_plane, float far_plane);
    [[nodiscard]] static Mat4 look_at(const Vec3& eye, const Vec3& target, const Vec3& up);
    // Inverse-transpose upper 3x3 (embedded in a 4x4) for transforming normals.
    [[nodiscard]] static Mat4 normal_matrix(const Mat4& model);

    [[nodiscard]] Vec4 operator*(const Vec4& v) const;
    [[nodiscard]] Mat4 operator*(const Mat4& o) const;
    [[nodiscard]] float* data() { return m; }
    [[nodiscard]] const float* data() const { return m; }
    [[nodiscard]] Vec3 transform_point(const Vec3& p) const;
    [[nodiscard]] Vec3 transform_direction(const Vec3& d) const;
    [[nodiscard]] bool approximately_equal(const Mat4& o, float eps = 1e-4f) const;
};

// Projects a world point through clip space; returns false when behind the
// near plane (w <= eps).
bool project_point(const Mat4& view_projection, const Vec3& world, float viewport_w,
                   float viewport_h, float* out_x, float* out_y, float* out_depth = nullptr);

} // namespace bamboo::scene3d
