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
// Native shared texture import (DMA-BUF/EGLImage on Linux, DXGI shared
// handles, IOSurface on macOS). Public API only: Dawn/WGPU types stay in
// src/gpu/shared_texture.cpp. The host imports a producer-owned texture,
// brackets GPU reads with begin_access()/end_access() using optional native
// fences, and samples the imported texture through the returned view.

#include <bamboo/gpu/GpuTypes.hpp>
#include <bamboo/gpu/Resources.hpp>

#include <cstdint>
#include <memory>
#include <string>

namespace bamboo::gpu {

class Device;

enum class SharedTextureKind : uint8_t {
    DmaBuf,            // Linux DMA-BUF (drm_format + drm_modifier + planes)
    EGLImage,          // EGLImage handle (native_handle)
    DXGISharedHandle,  // Windows DXGI shared handle (native_handle)
    D3D11Texture2D,    // Windows D3D11 texture (native_handle; see docs limits)
    IOSurface,         // macOS IOSurfaceRef (native_handle)
};

enum class SharedFenceKind : uint8_t {
    None = 0,
    SyncFD,            // Linux sync_file fd (fd)
    DXGISharedHandle,  // Windows DXGI fence shared handle (handle)
    MTLSharedEvent,    // macOS MTLSharedEvent (handle) + value
    EGLSync,           // EGL sync object (handle)
};

struct SharedTextureDmaBufPlane {
    int fd = -1;
    uint64_t offset = 0;
    uint32_t stride = 0;
};

struct SharedFenceDesc {
    SharedFenceKind kind = SharedFenceKind::None;
    // Linux sync_file fd (for SyncFD) or EGL sync handle via handle below.
    // Ownership of a SyncFD file descriptor transfers to Dawn when imported;
    // dup() it first if the producer also needs to close it.
    int fd = -1;
    // Windows DXGI shared handle / macOS MTLSharedEvent / EGL sync handle.
    void* handle = nullptr;
    // Timeline value for MTLSharedEvent; ignored by binary fences.
    uint64_t value = 0;
};

struct SharedTextureDesc {
    SharedTextureKind kind = SharedTextureKind::DmaBuf;
    uint32_t width = 0;
    uint32_t height = 0;
    TextureFormat format = TextureFormat::RGBA8Unorm;
    bool premultiplied = true;
    // DMA-BUF fields: drm_format is a DRM fourcc (e.g. DRM_FORMAT_ABGR8888
    // = 0x34324241 for RGBA8, DRM_FORMAT_ARGB8888 = 0x34325241 for BGRA8).
    // drm_modifier is the DRM format modifier; 0 is DRM_FORMAT_MOD_LINEAR.
    uint32_t drm_format = 0;
    uint64_t drm_modifier = 0;
    uint32_t plane_count = 0;
    SharedTextureDmaBufPlane planes[4]{};
    // EGLImage / DXGI shared handle / ID3D11Texture2D* / IOSurfaceRef.
    void* native_handle = nullptr;
    bool use_keyed_mutex = false;
    SharedFenceDesc fence{};
};

// Validates a descriptor without touching the GPU. Produces a clear error.
[[nodiscard]] bool validate_shared_texture_desc(const SharedTextureDesc& desc,
                                                std::string* error = nullptr);

// True when the device has the shared-texture memory feature needed by kind
// (checked through Dawn's enabled device features). A device created before
// shared features existed, or a backend without support, returns false.
[[nodiscard]] bool shared_texture_supported(const Device& device, SharedTextureKind kind);
[[nodiscard]] bool shared_fence_supported(const Device& device, SharedFenceKind kind);

[[nodiscard]] const char* to_string(SharedTextureKind kind);
[[nodiscard]] const char* to_string(SharedFenceKind kind);

// An imported shared texture with RAII ownership of the Dawn shared memory,
// imported fence and created texture/view. Copying shares ownership.
//
// Access protocol:
//   SharedTexture tex = device.import_shared_texture(desc, &error);
//   tex.begin_access();   // waits producer fence (if any), transitions layout
//   ... encode GPU passes sampling tex.view() ...
//   device.submit(encoder);
//   tex.end_access();     // after submission: Dawn EndAccess; this wrapper
//                         // currently discards the returned end fences
// end_access() must be called only after all command buffers that sample the
// texture have been submitted. There is no implicit wait_idle(). Producers that
// reuse a texture across frames must account for in-flight consumption (a
// texture ring or their own producer/consumer fence).
class SharedTexture {
public:
    SharedTexture();
    ~SharedTexture();
    SharedTexture(const SharedTexture&) = default;
    SharedTexture& operator=(const SharedTexture&) = default;
    SharedTexture(SharedTexture&&) noexcept = default;
    SharedTexture& operator=(SharedTexture&&) noexcept = default;

    [[nodiscard]] bool valid() const;
    explicit operator bool() const { return valid(); }
    [[nodiscard]] SharedTextureKind kind() const;
    [[nodiscard]] uint32_t width() const;
    [[nodiscard]] uint32_t height() const;
    [[nodiscard]] TextureFormat format() const;
    [[nodiscard]] bool premultiplied() const;
    [[nodiscard]] Texture texture() const;
    [[nodiscard]] TextureView view() const;

    // Begins GPU access. Uses the fence captured at import time unless a new
    // fence is supplied. No-op (true) when already inside an access.
    bool begin_access(bool initialized = true);
    bool begin_access(const SharedFenceDesc& fence, bool initialized = true);
    // Ends GPU access. Dawn produces consumer completion fences here; they
    // are not exported by this wrapper yet, so callers must not treat
    // end_access() as a signal the producer can immediately overwrite.
    bool end_access();
    [[nodiscard]] bool in_access() const;

    // Last import/access error, empty on success.
    [[nodiscard]] const std::string& error() const;
    [[nodiscard]] const std::string& diagnostics() const { return error(); }

private:
    friend class Device;
    struct Impl;
    explicit SharedTexture(std::shared_ptr<Impl> impl);
    std::shared_ptr<Impl> impl_{};
};

} // namespace bamboo::gpu
