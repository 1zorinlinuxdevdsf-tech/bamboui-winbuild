#include <bamboo/scene3d/Scene3D.hpp>

#include <algorithm>

namespace bamboo::scene3d {

Mat4 Camera::view() const {
    return Mat4::look_at(position, target, up);
}

Mat4 Camera::projection_matrix(float aspect) const {
    if (projection == Projection::Orthographic) {
        const float a = aspect > 1e-5f ? aspect : 1.0f;
        const float half_h = std::max(0.01f, ortho_height) * 0.5f;
        const float half_w = half_h * a;
        return Mat4::orthographic(-half_w, half_w, -half_h, half_h, near_plane, far_plane);
    }
    return Mat4::perspective(fov_deg, aspect, near_plane, far_plane);
}

Mat4 Camera::view_projection(float aspect) const {
    return projection_matrix(aspect) * view();
}

Mat4 SceneObject::model_matrix(float time_seconds) const {
    const Vec3 euler{
        rotation.x + spin.x * time_seconds,
        rotation.y + spin.y * time_seconds,
        rotation.z + spin.z * time_seconds,
    };
    return Mat4::translation(position) * Mat4::rotation_euler(euler.x, euler.y, euler.z) *
           Mat4::scale(scale);
}

SceneObject* Scene3D::find_object(std::string_view name) {
    for (SceneObject& obj : objects) {
        if (obj.name == name) return &obj;
    }
    return nullptr;
}

const SceneObject* Scene3D::find_object(std::string_view name) const {
    for (const SceneObject& obj : objects) {
        if (obj.name == name) return &obj;
    }
    return nullptr;
}

size_t Scene3D::draw_instance_count() const {
    size_t total = 0;
    for (const SceneObject& obj : objects) {
        total += obj.instances.empty() ? 1 : obj.instances.size();
    }
    return total;
}

} // namespace bamboo::scene3d
