#pragma once
// Reusable offscreen color (+ optional depth) render target. Resizing reuses
// the object; readback is explicit and synchronous.

#include <bamboo/gpu/GpuTypes.hpp>
#include <bamboo/gpu/Resources.hpp>

#include <memory>

namespace bamboo::gpu {

class Device;

class OffscreenTarget {
public:
    OffscreenTarget() = default;

    [[nodiscard]] bool valid() const;
    [[nodiscard]] uint32_t width() const;
    [[nodiscard]] uint32_t height() const;
    [[nodiscard]] TextureFormat format() const;
    [[nodiscard]] bool has_depth() const;
    [[nodiscard]] Texture color_texture() const;
    [[nodiscard]] TextureView color_view() const;
    [[nodiscard]] TextureView depth_view() const;
    explicit operator bool() const { return valid(); }

private:
    friend class Device;
    friend struct detail::Access;
    friend class CommandEncoder;
    std::shared_ptr<detail::OffscreenTargetHandle> handle_{};
    std::shared_ptr<detail::DeviceState> owner_{};
};

} // namespace bamboo::gpu
