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

#include <bamboo/ui/transform.hpp>

#include <bamboo/ui/style.hpp>

#include <algorithm>
#include <cmath>

namespace bamboo {

namespace {
constexpr float kPi = 3.14159265358979323846f;
constexpr float kDegToRad = kPi / 180.0f;
}

Mat4 Mat4::identity() {
    Mat4 out;
    out.m[0] = out.m[5] = out.m[10] = out.m[15] = 1.0f;
    return out;
}

Mat4 Mat4::translate(float x, float y, float z) {
    Mat4 out = identity();
    out.m[3] = x;
    out.m[7] = y;
    out.m[11] = z;
    return out;
}

Mat4 Mat4::scale(float x, float y, float z) {
    Mat4 out = identity();
    out.m[0] = x;
    out.m[5] = y;
    out.m[10] = z;
    return out;
}

Mat4 Mat4::rotate_x(float deg) {
    const float r = deg * kDegToRad;
    const float c = std::cos(r), s = std::sin(r);
    Mat4 out = identity();
    out.m[5] = c; out.m[6] = -s;
    out.m[9] = s; out.m[10] = c;
    return out;
}

Mat4 Mat4::rotate_y(float deg) {
    const float r = deg * kDegToRad;
    const float c = std::cos(r), s = std::sin(r);
    Mat4 out = identity();
    out.m[0] = c; out.m[2] = s;
    out.m[8] = -s; out.m[10] = c;
    return out;
}

Mat4 Mat4::rotate_z(float deg) {
    const float r = deg * kDegToRad;
    const float c = std::cos(r), s = std::sin(r);
    Mat4 out = identity();
    out.m[0] = c; out.m[1] = s;
    out.m[4] = -s; out.m[5] = c;
    return out;
}

Mat4 Mat4::skew(float ax_deg, float ay_deg) {
    Mat4 out = identity();
    out.m[1] = std::tan(ay_deg * kDegToRad);
    out.m[4] = std::tan(ax_deg * kDegToRad);
    return out;
}

Mat4 Mat4::perspective(float distance_px) {
    Mat4 out = identity();
    if (distance_px > 1e-4f) out.m[14] = -1.0f / distance_px;
    return out;
}

Mat4 Mat4::from_2d(float a, float b, float c, float d, float e, float f) {
    Mat4 out = identity();
    out.m[0] = a; out.m[1] = b;
    out.m[4] = c; out.m[5] = d;
    out.m[3] = e; out.m[7] = f;
    return out;
}

Mat4 Mat4::from_css_matrix3d(const float col_major[16]) {
    // CSS matrix3d is column-major: m[col*4 + row].
    Mat4 out;
    for (int row = 0; row < 4; ++row)
        for (int col = 0; col < 4; ++col) out.m[row * 4 + col] = col_major[col * 4 + row];
    return out;
}

Mat4 operator*(const Mat4& a, const Mat4& b) {
    Mat4 out;
    for (int row = 0; row < 4; ++row) {
        for (int col = 0; col < 4; ++col) {
            float sum = 0.0f;
            for (int k = 0; k < 4; ++k) sum += a.m[row * 4 + k] * b.m[k * 4 + col];
            out.m[row * 4 + col] = sum;
        }
    }
    return out;
}

bool mat4_is_identity(const Mat4& m) {
    for (int i = 0; i < 16; ++i) {
        const float want = (i % 5 == 0) ? 1.0f : 0.0f;
        if (std::fabs(m.m[i] - want) > 1e-5f) return false;
    }
    return true;
}

bool mat4_is_2d_affine(const Mat4& m) {
    return std::fabs(m.m[2]) < 1e-5f && std::fabs(m.m[6]) < 1e-5f &&
           std::fabs(m.m[8]) < 1e-5f && std::fabs(m.m[9]) < 1e-5f &&
           std::fabs(m.m[11]) < 1e-5f && std::fabs(m.m[14]) < 1e-6f &&
           std::fabs(m.m[10] - 1.0f) < 1e-5f && std::fabs(m.m[15] - 1.0f) < 1e-5f;
}

Point3 transform_point(const Mat4& m, float x, float y, float z) {
    Point3 out;
    out.x = m.m[0] * x + m.m[1] * y + m.m[2] * z + m.m[3];
    out.y = m.m[4] * x + m.m[5] * y + m.m[6] * z + m.m[7];
    out.z = m.m[8] * x + m.m[9] * y + m.m[10] * z + m.m[11];
    out.w = m.m[12] * x + m.m[13] * y + m.m[14] * z + m.m[15];
    return out;
}

bool project_point(const Mat4& m, float x, float y, float z, float* sx, float* sy,
                   float* w_out) {
    const Point3 p = transform_point(m, x, y, z);
    if (std::fabs(p.w) < 1e-6f) return false;
    const float inv = 1.0f / p.w;
    *sx = p.x * inv;
    *sy = p.y * inv;
    if (w_out) *w_out = p.w;
    return true;
}

Mat4 transform_list_matrix(const TransformValue& value, float width, float height) {
    Mat4 out = Mat4::identity();
    for (const TransformOp& op : value.ops) {
        Mat4 step = Mat4::identity();
        switch (op.kind) {
        case TransformOp::Kind::Translate: {
            const float tx = op.x_percent ? op.x * 0.01f * width : op.x;
            const float ty = op.y_percent ? op.y * 0.01f * height : op.y;
            step = Mat4::translate(tx, ty, 0.0f);
            break;
        }
        case TransformOp::Kind::TranslateZ:
            step = Mat4::translate(0.0f, 0.0f, op.x);
            break;
        case TransformOp::Kind::Scale:
            step = Mat4::scale(op.x, op.y, 1.0f);
            break;
        case TransformOp::Kind::ScaleZ:
            step = Mat4::scale(1.0f, 1.0f, op.x);
            break;
        case TransformOp::Kind::Rotate:
        case TransformOp::Kind::RotateZ:
            step = Mat4::rotate_z(op.x);
            break;
        case TransformOp::Kind::RotateX:
            step = Mat4::rotate_x(op.x);
            break;
        case TransformOp::Kind::RotateY:
            step = Mat4::rotate_y(op.x);
            break;
        case TransformOp::Kind::Skew:
            step = Mat4::skew(op.x, op.y);
            break;
        case TransformOp::Kind::Matrix:
            step = Mat4::from_2d(op.a, op.b, op.c, op.d, op.e, op.f);
            break;
        case TransformOp::Kind::Perspective:
            step = Mat4::perspective(op.x);
            break;
        case TransformOp::Kind::Matrix3d:
            step = Mat4::from_css_matrix3d(op.m);
            break;
        }
        out = out * step;
    }
    return out;
}

namespace {
constexpr float kTransformEps = 1e-5f;
}

bool style_has_paint_transform(const Style& style) {
    if (style.transform_matrix_valid) return !mat4_is_identity(style.transform_matrix);
    return std::fabs(style.anim_rotate_deg) > kTransformEps ||
           std::fabs(style.anim_skew_x_deg) > kTransformEps ||
           std::fabs(style.anim_skew_y_deg) > kTransformEps ||
           std::fabs(style.anim_rotate_x_deg) > kTransformEps ||
           std::fabs(style.anim_rotate_y_deg) > kTransformEps ||
           std::fabs(style.anim_translate_z) > kTransformEps ||
           std::fabs(style.anim_scale_z - 1.0f) > kTransformEps ||
           style.anim_perspective_px > kTransformEps;
}

Mat4 style_transform_matrix(const Style& style, float box_x, float box_y, float box_w,
                            float box_h) {
    const float cx = box_x + box_w * 0.5f;
    const float cy = box_y + box_h * 0.5f;
    if (style.transform_matrix_valid) {
        // Stored matrix is in local box coordinates with origin at the box
        // centre (the renderer applies it via translate(centre) * M * translate(-centre)).
        return mat4_about_origin(style.transform_matrix, cx, cy);
    }
    Mat4 local = Mat4::identity();
    const float tx = style.anim_offset_x + box_w * style.anim_translate_pct_x * 0.01f +
                     box_w * style.anim_translate_pct_x * 0.0f;
    const float ty = style.anim_offset_y + box_h * style.anim_translate_pct_y * 0.01f;
    local = local * Mat4::translate(tx, ty, style.anim_translate_z);
    if (style.anim_perspective_px > kTransformEps) {
        local = local * Mat4::perspective(style.anim_perspective_px);
    }
    local = local * Mat4::rotate_x(style.anim_rotate_x_deg);
    local = local * Mat4::rotate_y(style.anim_rotate_y_deg);
    local = local * Mat4::rotate_z(style.anim_rotate_deg);
    local = local * Mat4::skew(style.anim_skew_x_deg, style.anim_skew_y_deg);
    local = local * Mat4::scale(style.anim_scale * style.anim_scale_x,
                                style.anim_scale * style.anim_scale_y, style.anim_scale_z);
    return mat4_about_origin(local, cx, cy);
}

Mat4 mat4_about_origin(const Mat4& m, float origin_x, float origin_y) {
    return Mat4::translate(origin_x, origin_y, 0.0f) * m *
           Mat4::translate(-origin_x, -origin_y, -origin_x * 0.0f);
}

Mat4 mat4_inverse_affine(const Mat4& m) {
    // General 4x4 cofactor inverse, used for the rect/world local mapping.
    const float* a = m.m;
    float inv[16];
    inv[0] = a[5] * a[10] * a[15] - a[5] * a[11] * a[14] - a[9] * a[6] * a[15] +
             a[9] * a[7] * a[14] + a[13] * a[6] * a[11] - a[13] * a[7] * a[10];
    inv[4] = -a[4] * a[10] * a[15] + a[4] * a[11] * a[14] + a[8] * a[6] * a[15] -
             a[8] * a[7] * a[14] - a[12] * a[6] * a[11] + a[12] * a[7] * a[10];
    inv[8] = a[4] * a[9] * a[15] - a[4] * a[11] * a[13] - a[8] * a[5] * a[15] +
             a[8] * a[7] * a[13] + a[12] * a[5] * a[11] - a[12] * a[7] * a[9];
    inv[12] = -a[4] * a[9] * a[14] + a[4] * a[10] * a[13] + a[8] * a[5] * a[14] -
              a[8] * a[6] * a[13] - a[12] * a[5] * a[10] + a[12] * a[6] * a[9];
    inv[1] = -a[1] * a[10] * a[15] + a[1] * a[11] * a[14] + a[9] * a[2] * a[15] -
             a[9] * a[3] * a[14] - a[13] * a[2] * a[11] + a[13] * a[3] * a[10];
    inv[5] = a[0] * a[10] * a[15] - a[0] * a[11] * a[14] - a[8] * a[2] * a[15] +
             a[8] * a[3] * a[14] + a[12] * a[2] * a[11] - a[12] * a[3] * a[10];
    inv[9] = -a[0] * a[9] * a[15] + a[0] * a[11] * a[13] + a[8] * a[1] * a[15] -
             a[8] * a[3] * a[13] - a[12] * a[1] * a[11] + a[12] * a[3] * a[9];
    inv[13] = a[0] * a[9] * a[14] - a[0] * a[10] * a[13] - a[8] * a[1] * a[14] +
              a[8] * a[2] * a[13] + a[12] * a[1] * a[10] - a[12] * a[2] * a[9];
    inv[2] = a[1] * a[6] * a[15] - a[1] * a[7] * a[14] - a[5] * a[2] * a[15] +
             a[5] * a[3] * a[14] + a[13] * a[2] * a[7] - a[13] * a[3] * a[6];
    inv[6] = -a[0] * a[6] * a[15] + a[0] * a[7] * a[14] + a[4] * a[2] * a[15] -
             a[4] * a[3] * a[14] - a[12] * a[2] * a[7] + a[12] * a[3] * a[6];
    inv[10] = a[0] * a[5] * a[15] - a[0] * a[7] * a[13] - a[4] * a[1] * a[15] +
              a[4] * a[3] * a[13] + a[12] * a[1] * a[7] - a[12] * a[3] * a[5];
    inv[14] = -a[0] * a[5] * a[14] + a[0] * a[6] * a[13] + a[4] * a[1] * a[14] -
              a[4] * a[2] * a[13] - a[12] * a[1] * a[6] + a[12] * a[2] * a[5];
    inv[3] = -a[1] * a[6] * a[11] + a[1] * a[7] * a[10] + a[5] * a[2] * a[11] -
             a[5] * a[3] * a[10] - a[9] * a[2] * a[7] + a[9] * a[3] * a[6];
    inv[7] = a[0] * a[6] * a[11] - a[0] * a[7] * a[10] - a[4] * a[2] * a[11] +
             a[4] * a[3] * a[10] + a[8] * a[2] * a[7] - a[8] * a[3] * a[6];
    inv[11] = -a[0] * a[5] * a[11] + a[0] * a[7] * a[9] + a[4] * a[1] * a[11] -
              a[4] * a[3] * a[9] - a[8] * a[1] * a[7] + a[8] * a[3] * a[5];
    inv[15] = a[0] * a[5] * a[10] - a[0] * a[6] * a[9] - a[4] * a[1] * a[10] +
              a[4] * a[2] * a[9] + a[8] * a[1] * a[6] - a[8] * a[2] * a[5];
    float det = a[0] * inv[0] + a[1] * inv[4] + a[2] * inv[8] + a[3] * inv[12];
    Mat4 out = Mat4::identity();
    if (std::fabs(det) < 1e-12f) return out;
    det = 1.0f / det;
    for (int i = 0; i < 16; ++i) out.m[i] = inv[i] * det;
    return out;
}

} // namespace bamboo
