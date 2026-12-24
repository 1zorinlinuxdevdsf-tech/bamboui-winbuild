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
#include <cstdint>
#include <vector>

namespace bamboo {

// One CSS transform list entry. The 2D ops are shared with the CSS property
// registry; the 3D additions are projected to 2D at paint time by Mat4.
struct TransformOp {
    enum class Kind : uint8_t {
        Translate,
        Scale,
        Rotate,
        Skew,
        Matrix,
        TranslateZ,
        RotateX,
        RotateY,
        RotateZ,
        ScaleZ,
        Perspective,
        Matrix3d,
    };
    Kind kind = Kind::Translate;
    float x = 0.0f;
    float y = 0.0f;
    // translate()/scale() percentages resolve against the node box at paint.
    bool x_percent = false;
    bool y_percent = false;
    // 2D matrix(a, b, c, d, e, f) or scale z / rotate axis angle storage.
    float a = 1.0f, b = 0.0f, c = 0.0f, d = 1.0f, e = 0.0f, f = 0.0f;
    // matrix3d() column-major values as written in CSS.
    float m[16]{};
};

struct TransformValue {
    std::vector<TransformOp> ops;
};

// Canonical decomposed 2D state. Rotation/skew/components are painted by the
// renderer; the extra 3D fields carry the sampled state for components.
struct Transform2D {
    float tx_px = 0.0f;
    float ty_px = 0.0f;
    float tx_pct = 0.0f;
    float ty_pct = 0.0f;
    float scale_x = 1.0f;
    float scale_y = 1.0f;
    float rotate_deg = 0.0f;
    float skew_x_deg = 0.0f;
    float skew_y_deg = 0.0f;
    // 3D / perspective state (defaults keep existing 2D tests exact).
    float translate_z = 0.0f;
    float scale_z = 1.0f;
    float rotate_x_deg = 0.0f;
    float rotate_y_deg = 0.0f;
    float perspective_px = 0.0f;
};

// Row-major 4x4 matrix, column-vector convention: p' = M * p.
struct Mat4 {
    float m[16]{};

    [[nodiscard]] static Mat4 identity();
    [[nodiscard]] static Mat4 translate(float x, float y, float z = 0.0f);
    [[nodiscard]] static Mat4 scale(float x, float y, float z = 1.0f);
    [[nodiscard]] static Mat4 rotate_x(float deg);
    [[nodiscard]] static Mat4 rotate_y(float deg);
    [[nodiscard]] static Mat4 rotate_z(float deg);
    [[nodiscard]] static Mat4 skew(float ax_deg, float ay_deg);
    [[nodiscard]] static Mat4 perspective(float distance_px);
    [[nodiscard]] static Mat4 from_2d(float a, float b, float c, float d, float e, float f);
    [[nodiscard]] static Mat4 from_css_matrix3d(const float col_major[16]);
};

[[nodiscard]] Mat4 operator*(const Mat4& a, const Mat4& b);
[[nodiscard]] bool mat4_is_identity(const Mat4& m);
[[nodiscard]] bool mat4_is_2d_affine(const Mat4& m);

struct Point3 {
    float x = 0.0f;
    float y = 0.0f;
    float z = 0.0f;
    float w = 1.0f;
};

// Homogeneous product M * (x, y, z, 1).
[[nodiscard]] Point3 transform_point(const Mat4& m, float x, float y, float z = 0.0f);
// Screen projection with the CSS perspective divide (w clamped away from 0).
[[nodiscard]] bool project_point(const Mat4& m, float x, float y, float z,
                                 float* sx, float* sy, float* w_out = nullptr);

// Builds the CSS matrix of a transform list. width/height resolve px/percent
// translation (percent needs the node box). The returned matrix still expects
// transform-origin to be applied by the caller (or use style_transform_matrix).
[[nodiscard]] Mat4 transform_list_matrix(const TransformValue& value, float width,
                                         float height);
// Composes the Style-derived transform (2D fields, 3D fields, or the stored
// matrix3d-produced matrix) around the box centre (CSS transform-origin 50% 50%).
struct Style;
[[nodiscard]] Mat4 style_transform_matrix(const Style& style, float box_x, float box_y,
                                          float box_w, float box_h);
[[nodiscard]] bool style_has_paint_transform(const Style& style);

// Maps local CSS coordinates [0..w]x[0..h] (origin box top-left) through a
// transform matrix with the given origin offset.
[[nodiscard]] Mat4 mat4_about_origin(const Mat4& m, float origin_x, float origin_y);
[[nodiscard]] Mat4 mat4_inverse_affine(const Mat4& m);

} // namespace bamboo
