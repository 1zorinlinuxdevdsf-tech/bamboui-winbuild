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

// SharedTexture public API tests: portable descriptor validation and graceful
// unsupported/import behavior. GPU import is only attempted when a headless
// Dawn device exists; real DMA-BUF/EGLImage/IOKit producers are not required.

#include <bamboo/gpu/Device.hpp>
#include <bamboo/gpu/SharedTexture.hpp>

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

bamboo::gpu::SharedTextureDesc valid_dmabuf() {
    using namespace bamboo::gpu;
    SharedTextureDesc desc;
    desc.kind = SharedTextureKind::DmaBuf;
    desc.width = 64;
    desc.height = 32;
    desc.format = TextureFormat::RGBA8Unorm;
    desc.drm_format = 0x34324241u; // DRM_FORMAT_ABGR8888
    desc.drm_modifier = 0;
    desc.plane_count = 1;
    desc.planes[0].fd = 3;
    desc.planes[0].offset = 0;
    desc.planes[0].stride = 256;
    return desc;
}
} // namespace

int main() {
    using namespace bamboo::gpu;

    // ── Descriptor validation (no GPU needed) ──────────────────────────────
    {
        SharedTextureDesc desc = valid_dmabuf();
        std::string error;
        check(validate_shared_texture_desc(desc, &error), "valid DMA-BUF descriptor accepted");
        check(error.empty(), "valid descriptor leaves error empty");

        desc.width = 0;
        check(!validate_shared_texture_desc(desc, &error), "zero width rejected");
        check(error.find("width") != std::string::npos, "zero width error is clear");

        desc = valid_dmabuf();
        desc.height = 0;
        check(!validate_shared_texture_desc(desc, &error), "zero height rejected");

        desc = valid_dmabuf();
        desc.plane_count = 0;
        check(!validate_shared_texture_desc(desc, &error), "zero DMA-BUF planes rejected");

        desc = valid_dmabuf();
        desc.plane_count = 5;
        check(!validate_shared_texture_desc(desc, &error), "too many DMA-BUF planes rejected");

        desc = valid_dmabuf();
        desc.planes[0].fd = -1;
        check(!validate_shared_texture_desc(desc, &error), "negative DMA-BUF fd rejected");
        check(error.find("fd") != std::string::npos, "fd error names fd");

        desc = valid_dmabuf();
        desc.planes[0].stride = 16;
        check(!validate_shared_texture_desc(desc, &error), "short stride rejected");
        check(error.find("stride") != std::string::npos, "stride error names stride");

        desc = valid_dmabuf();
        desc.drm_format = 0;
        check(!validate_shared_texture_desc(desc, &error), "missing DRM fourcc rejected");

        desc = valid_dmabuf();
        desc.format = TextureFormat::Depth32Float;
        check(!validate_shared_texture_desc(desc, &error), "depth format rejected");

        desc = valid_dmabuf();
        desc.width = 20000;
        check(!validate_shared_texture_desc(desc, &error), "oversized texture rejected");

        desc = valid_dmabuf();
        desc.fence.kind = SharedFenceKind::SyncFD;
        desc.fence.fd = -1;
        check(!validate_shared_texture_desc(desc, &error), "SyncFD fence requires fd");
        desc.fence.fd = 7;
        check(validate_shared_texture_desc(desc, &error), "SyncFD fence with fd accepted");

        desc = valid_dmabuf();
        desc.fence.kind = SharedFenceKind::MTLSharedEvent;
        desc.fence.handle = nullptr;
        check(!validate_shared_texture_desc(desc, &error), "MTLSharedEvent fence requires handle");
        desc.fence.handle = reinterpret_cast<void*>(uintptr_t(1));
        desc.fence.value = 42;
        check(validate_shared_texture_desc(desc, &error), "MTLSharedEvent fence accepted");

        SharedTextureDesc egl;
        egl.kind = SharedTextureKind::EGLImage;
        egl.width = 16;
        egl.height = 16;
        egl.format = TextureFormat::BGRA8Unorm;
        check(!validate_shared_texture_desc(egl, &error), "EGLImage requires native handle");
        egl.native_handle = reinterpret_cast<void*>(uintptr_t(0x10));
        check(validate_shared_texture_desc(egl, &error), "EGLImage with handle accepted");

        SharedTextureDesc ios;
        ios.kind = SharedTextureKind::IOSurface;
        ios.width = 8;
        ios.height = 8;
        check(!validate_shared_texture_desc(ios, &error), "IOSurface requires native handle");
        ios.native_handle = reinterpret_cast<void*>(uintptr_t(0x20));
        check(validate_shared_texture_desc(ios, &error), "IOSurface with handle accepted");

        SharedTextureDesc dxgi;
        dxgi.kind = SharedTextureKind::DXGISharedHandle;
        dxgi.width = 8;
        dxgi.height = 8;
        check(!validate_shared_texture_desc(dxgi, &error), "DXGI requires native handle");
        dxgi.native_handle = reinterpret_cast<void*>(uintptr_t(0x30));
        check(validate_shared_texture_desc(dxgi, &error), "DXGI with handle accepted");

        SharedTextureDesc d3d;
        d3d.kind = SharedTextureKind::D3D11Texture2D;
        d3d.width = 8;
        d3d.height = 8;
        d3d.native_handle = reinterpret_cast<void*>(uintptr_t(0x40));
        check(validate_shared_texture_desc(d3d, &error), "D3D11 descriptor validates structurally");

        check(std::string(to_string(SharedTextureKind::DmaBuf)) == "DmaBuf",
              "kind to_string works");
        check(std::string(to_string(SharedFenceKind::SyncFD)) == "SyncFD",
              "fence to_string works");
    }

    // Default object is invalid and safe to call.
    {
        SharedTexture tex;
        check(!tex.valid(), "default SharedTexture is invalid");
        check(!tex.begin_access(), "default begin_access fails gracefully");
        check(!tex.end_access(), "default end_access fails gracefully");
        check(tex.error().empty(), "default error is empty");
    }

    // ── Headless device probe / graceful import behavior ───────────────────
    std::string device_error;
    auto device = Device::create_headless({}, &device_error);
    if (!device || !device->valid()) {
        std::printf("SKIP shared texture GPU device: %s\n", device_error.c_str());
        std::printf("shared texture tests (no device): %d failure(s)\n", g_failures);
        return g_failures == 0 ? 0 : 1;
    }

    const bool dma_supported = shared_texture_supported(*device, SharedTextureKind::DmaBuf);
    const bool egl_supported = shared_texture_supported(*device, SharedTextureKind::EGLImage);
    std::printf("shared texture support: DMA-BUF=%d EGLImage=%d SyncFD=%d\n",
                int(dma_supported), int(egl_supported),
                int(shared_fence_supported(*device, SharedFenceKind::SyncFD)));

    // Invalid descriptor is rejected before touching the backend.
    {
        SharedTextureDesc desc = valid_dmabuf();
        desc.plane_count = 0;
        std::string error;
        SharedTexture tex = device->import_shared_texture(desc, &error);
        check(!tex.valid(), "import rejects invalid descriptor");
        check(error.find("DMA-BUF") != std::string::npos,
              "import error explains descriptor problem");
    }

    // Unsupported feature produces a clear error and invalid wrapper.
    if (!dma_supported) {
        SharedTextureDesc desc = valid_dmabuf();
        std::string error;
        SharedTexture tex = device->import_shared_texture(desc, &error);
        check(!tex.valid(), "unsupported DMA-BUF import returns invalid texture");
        check(error.find("not enabled") != std::string::npos ||
                  error.find("could not import") != std::string::npos,
              "unsupported import error is clear");
    } else {
        std::printf("SKIP direct DMA-BUF import (feature advertised on this adapter)\n");
    }

    if (!egl_supported) {
        SharedTextureDesc desc;
        desc.kind = SharedTextureKind::EGLImage;
        desc.width = 16;
        desc.height = 16;
        desc.native_handle = reinterpret_cast<void*>(uintptr_t(0x1234));
        std::string error;
        SharedTexture tex = device->import_shared_texture(desc, &error);
        check(!tex.valid(), "unsupported EGLImage import returns invalid texture");
        check(error.find("not enabled") != std::string::npos ||
                  error.find("could not import") != std::string::npos,
              "unsupported EGLImage error is clear");
    } else {
        std::printf("SKIP direct EGLImage import (feature advertised on this adapter)\n");
    }

    // Fence probe agrees with device feature table.
    check(shared_fence_supported(*device, SharedFenceKind::None),
          "None fence is always supported");
    if (dma_supported && !shared_fence_supported(*device, SharedFenceKind::SyncFD)) {
        SharedTextureDesc desc = valid_dmabuf();
        desc.fence.kind = SharedFenceKind::SyncFD;
        desc.fence.fd = 0;
        std::string error;
        SharedTexture tex = device->import_shared_texture(desc, &error);
        check(!tex.valid(), "SyncFD import without feature rejected");
        check(error.find("SharedFence") != std::string::npos ||
                  error.find("SyncFD") != std::string::npos ||
                  error.find("could not import") != std::string::npos,
              "fence feature error is clear");
    }

    std::printf("shared texture tests: %d failure(s)\n", g_failures);
    return g_failures == 0 ? 0 : 1;
}
