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

#include <bamboo/scene3d/Math3D.hpp>

#include <algorithm>
#include <cmath>

namespace bamboo::scene3d {

Mat4 Mat4::zero() { return Mat4{}; }

Mat4 Mat4::identity() {
    Mat4 out;
    out.m[0] = out.m[5] = out.m[10] = out.m[15] = 1.0f;
    return out;
}

Mat4 Mat4::translation(const Vec3& t) {
    Mat4 out = identity();
    out.m[12] = t.x;
    out.m[13] = t.y;
    out.m[14] = t.z;
    return out;
}

Mat4 Mat4::scale(const Vec3& s) {
    Mat4 out;
    out.m[0] = s.x;
    out.m[5] = s.y;
    out.m[10] = s.z;
    out.m[15] = 1.0f;
    return out;
}

Mat4 Mat4::rotation_x(float degrees) {
    const float r = degrees * kDegToRad;
    const float c = std::cos(r), s = std::sin(r);
    Mat4 out = identity();
    out.m[5] = c;
    out.m[6] = s;
    out.m[9] = -s;
    out.m[10] = c;
    return out;
}

Mat4 Mat4::rotation_y(float degrees) {
    const float r = degrees * kDegToRad;
    const float c = std::cos(r), s = std::sin(r);
    Mat4 out = identity();
    out.m[0] = c;
    out.m[2] = -s;
    out.m[8] = s;
    out.m[10] = c;
    return out;
}

Mat4 Mat4::rotation_z(float degrees) {
    const float r = degrees * kDegToRad;
    const float c = std::cos(r), s = std::sin(r);
    Mat4 out = identity();
    out.m[0] = c;
    out.m[1] = s;
    out.m[4] = -s;
    out.m[5] = c;
    return out;
}

Mat4 Mat4::rotation_euler(float deg_x, float deg_y, float deg_z) {
    return rotation_y(deg_y) * rotation_x(deg_x) * rotation_z(deg_z);
}

Mat4 Mat4::perspective(float fov_y_degrees, float aspect, float near_plane, float far_plane) {
    Mat4 out;
    const float fov = std::max(1.0f, std::min(fov_y_degrees, 170.0f)) * kDegToRad;
    const float f = 1.0f / std::tan(fov * 0.5f);
    const float a = aspect > 1e-5f ? aspect : 1.0f;
    const float n = std::max(1e-4f, near_plane);
    const float far = std::max(n + 1e-3f, far_plane);
    out.m[0] = f / a;
    out.m[5] = f;
    out.m[10] = (far + n) / (n - far);
    out.m[11] = -1.0f;
    out.m[14] = (2.0f * far * n) / (n - far);
    return out;
}

Mat4 Mat4::orthographic(float left, float right, float bottom, float top, float near_plane,
                        float far_plane) {
    Mat4 out = identity();
    const float rl = (right - left) != 0.0f ? right - left : 1.0f;
    const float tb = (top - bottom) != 0.0f ? top - bottom : 1.0f;
    const float fn = (far_plane - near_plane) != 0.0f ? far_plane - near_plane : 1.0f;
    out.m[0] = 2.0f / rl;
    out.m[5] = 2.0f / tb;
    out.m[10] = -2.0f / fn;
    out.m[12] = -(right + left) / rl;
    out.m[13] = -(top + bottom) / tb;
    out.m[14] = -(far_plane + near_plane) / fn;
    return out;
}

Mat4 Mat4::look_at(const Vec3& eye, const Vec3& target, const Vec3& up) {
    Vec3 f = (target - eye).normalized();
    if (f.length() < 1e-6f) f = {0.0f, 0.0f, -1.0f};
    Vec3 up_used = up.length() > 1e-6f ? up.normalized() : Vec3{0.0f, 1.0f, 0.0f};
    Vec3 s = cross(f, up_used).normalized();
    if (s.length() < 1e-6f) {
        // Degenerate up parallel to forward: pick a stable fallback.
        up_used = std::fabs(f.y) < 0.9f ? Vec3{0.0f, 1.0f, 0.0f} : Vec3{0.0f, 0.0f, 1.0f};
        s = cross(f, up_used).normalized();
    }
    const Vec3 u = cross(s, f);
    Mat4 out = identity();
    out.m[0] = s.x; out.m[4] = s.y; out.m[8] = s.z;
    out.m[1] = u.x; out.m[5] = u.y; out.m[9] = u.z;
    out.m[2] = -f.x; out.m[6] = -f.y; out.m[10] = -f.z;
    out.m[12] = -dot(s, eye);
    out.m[13] = -dot(u, eye);
    out.m[14] = dot(f, eye);
    return out;
}

Mat4 Mat4::normal_matrix(const Mat4& model) {
    const float a = model.m[0], b = model.m[1], c = model.m[2];
    const float d = model.m[4], e = model.m[5], f = model.m[6];
    const float g = model.m[8], h = model.m[9], i = model.m[10];
    // Cofactor matrix (already inverse-transpose up to determinant sign).
    const float c00 = e * i - f * h;
    const float c01 = -(d * i - f * g);
    const float c02 = d * h - e * g;
    const float c10 = -(b * i - c * h);
    const float c11 = a * i - c * g;
    const float c12 = -(a * h - b * g);
    const float c20 = b * f - c * e;
    const float c21 = -(a * f - c * d);
    const float c22 = a * e - b * d;
    const float det = a * c00 + b * c01 + c * c02;
    const float inv_det = std::fabs(det) > 1e-12f ? 1.0f / det : 1.0f;
    Mat4 out = identity();
    // Cofactor transposed? For normal matrix = transpose(inverse(M)); inverse
    // = adj/det where adj = transpose(cofactor). So transpose(inverse) =
    // cofactor / det. Stored column-major.
    out.m[0] = c00 * inv_det; out.m[4] = c10 * inv_det; out.m[8] = c20 * inv_det;
    out.m[1] = c01 * inv_det; out.m[5] = c11 * inv_det; out.m[9] = c21 * inv_det;
    out.m[2] = c02 * inv_det; out.m[6] = c12 * inv_det; out.m[10] = c22 * inv_det;
    return out;
}

Vec4 Mat4::operator*(const Vec4& v) const {
    return {
        m[0] * v.x + m[4] * v.y + m[8] * v.z + m[12] * v.w,
        m[1] * v.x + m[5] * v.y + m[9] * v.z + m[13] * v.w,
        m[2] * v.x + m[6] * v.y + m[10] * v.z + m[14] * v.w,
        m[3] * v.x + m[7] * v.y + m[11] * v.z + m[15] * v.w,
    };
}

Mat4 Mat4::operator*(const Mat4& o) const {
    Mat4 out;
    for (int c = 0; c < 4; ++c) {
        for (int r = 0; r < 4; ++r) {
            float sum = 0.0f;
            for (int k = 0; k < 4; ++k) sum += m[k * 4 + r] * o.m[c * 4 + k];
            out.m[c * 4 + r] = sum;
        }
    }
    return out;
}

Vec3 Mat4::transform_point(const Vec3& p) const {
    const Vec4 r = (*this) * Vec4{p.x, p.y, p.z, 1.0f};
    const float w = std::fabs(r.w) > 1e-8f ? r.w : 1.0f;
    return {r.x / w, r.y / w, r.z / w};
}

Vec3 Mat4::transform_direction(const Vec3& d) const {
    const Vec4 r = (*this) * Vec4{d.x, d.y, d.z, 0.0f};
    return {r.x, r.y, r.z};
}

bool Mat4::approximately_equal(const Mat4& o, float eps) const {
    for (int i = 0; i < 16; ++i) {
        if (std::fabs(m[i] - o.m[i]) > eps) return false;
    }
    return true;
}

bool project_point(const Mat4& view_projection, const Vec3& world, float viewport_w,
                   float viewport_h, float* out_x, float* out_y, float* out_depth) {
    const Vec4 clip = view_projection * Vec4{world.x, world.y, world.z, 1.0f};
    if (clip.w <= 1e-5f) return false;
    const float ndc_x = clip.x / clip.w;
    const float ndc_y = clip.y / clip.w;
    const float ndc_z = clip.z / clip.w;
    if (out_x) *out_x = (ndc_x * 0.5f + 0.5f) * viewport_w;
    if (out_y) *out_y = (0.5f - ndc_y * 0.5f) * viewport_h;
    if (out_depth) *out_depth = ndc_z;
    return true;
}

} // namespace bamboo::scene3d
