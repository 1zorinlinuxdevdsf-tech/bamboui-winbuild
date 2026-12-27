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

#include <bamboo/gpu/SharedTexture.hpp>

#include "internal.hpp"

#include <bamboo/core/log.hpp>

#include <algorithm>
#include <cstring>
#include <string>
#include <vector>

namespace bamboo::gpu {

namespace {

bool feature_for_kind(SharedTextureKind kind, wgpu::FeatureName& out) {
    switch (kind) {
        case SharedTextureKind::DmaBuf:
            out = wgpu::FeatureName::SharedTextureMemoryDmaBuf;
            return true;
        case SharedTextureKind::EGLImage:
            out = wgpu::FeatureName::SharedTextureMemoryEGLImage;
            return true;
        case SharedTextureKind::DXGISharedHandle:
            out = wgpu::FeatureName::SharedTextureMemoryDXGISharedHandle;
            return true;
        case SharedTextureKind::D3D11Texture2D:
            out = wgpu::FeatureName::SharedTextureMemoryD3D11Texture2D;
            return true;
        case SharedTextureKind::IOSurface:
            out = wgpu::FeatureName::SharedTextureMemoryIOSurface;
            return true;
    }
    return false;
}

bool feature_for_fence(SharedFenceKind kind, wgpu::FeatureName& out) {
    switch (kind) {
        case SharedFenceKind::None:
            return true;
        case SharedFenceKind::SyncFD:
            out = wgpu::FeatureName::SharedFenceSyncFD;
            return true;
        case SharedFenceKind::DXGISharedHandle:
            out = wgpu::FeatureName::SharedFenceDXGISharedHandle;
            return true;
        case SharedFenceKind::MTLSharedEvent:
            out = wgpu::FeatureName::SharedFenceMTLSharedEvent;
            return true;
        case SharedFenceKind::EGLSync:
            out = wgpu::FeatureName::SharedFenceEGLSync;
            return true;
    }
    return false;
}

uint32_t bytes_per_pixel(TextureFormat format) {
    switch (format) {
        case TextureFormat::RGBA16Float:
            return 8;
        case TextureFormat::RGBA8Unorm:
        case TextureFormat::BGRA8Unorm:
            return 4;
        default:
            return 0;
    }
}

void set_error(std::string* error, const std::string& message) {
    if (error) *error = message;
}

bool validate_fence(const SharedFenceDesc& fence, std::string* error) {
    switch (fence.kind) {
        case SharedFenceKind::None:
            return true;
        case SharedFenceKind::SyncFD:
            if (fence.fd < 0) {
                set_error(error, "shared fence: SyncFD requires a non-negative fd");
                return false;
            }
            return true;
        case SharedFenceKind::DXGISharedHandle:
        case SharedFenceKind::MTLSharedEvent:
        case SharedFenceKind::EGLSync:
            if (!fence.handle) {
                set_error(error, "shared fence: native handle is null");
                return false;
            }
            return true;
    }
    set_error(error, "shared fence: unknown fence kind");
    return false;
}

bool import_fence(wgpu::Device device, const SharedFenceDesc& desc,
                  wgpu::SharedFence& out, std::string* error) {
    if (desc.kind == SharedFenceKind::None) return true;
    if (!validate_fence(desc, error)) return false;
    if (!device) {
        set_error(error, "shared fence: device is not valid");
        return false;
    }
    wgpu::FeatureName feature{};
    if (!feature_for_fence(desc.kind, feature) ||
        !static_cast<bool>(device.HasFeature(feature))) {
        set_error(error, std::string("shared fence: feature ") +
                             std::string(to_string(desc.kind)) +
                             " is not enabled on this device");
        return false;
    }
    wgpu::SharedFenceDescriptor fd{};
    fd.label = "bamboo shared fence";
    switch (desc.kind) {
        case SharedFenceKind::SyncFD: {
            wgpu::SharedFenceSyncFDDescriptor sync{};
            sync.handle = desc.fd;
            fd.nextInChain = &sync;
            out = device.ImportSharedFence(&fd);
            break;
        }
        case SharedFenceKind::DXGISharedHandle: {
            wgpu::SharedFenceDXGISharedHandleDescriptor dxgi{};
            dxgi.handle = desc.handle;
            fd.nextInChain = &dxgi;
            out = device.ImportSharedFence(&fd);
            break;
        }
        case SharedFenceKind::MTLSharedEvent: {
            wgpu::SharedFenceMTLSharedEventDescriptor mtl{};
            mtl.sharedEvent = desc.handle;
            fd.nextInChain = &mtl;
            out = device.ImportSharedFence(&fd);
            break;
        }
        case SharedFenceKind::EGLSync: {
            wgpu::SharedFenceEGLSyncDescriptor egl{};
            egl.sync = desc.handle;
            fd.nextInChain = &egl;
            out = device.ImportSharedFence(&fd);
            break;
        }
        case SharedFenceKind::None:
            return true;
    }
    if (!out) {
        set_error(error, std::string("shared fence: Dawn could not import ") +
                             std::string(to_string(desc.kind)));
        return false;
    }
    return true;
}

} // namespace

const char* to_string(SharedTextureKind kind) {
    switch (kind) {
        case SharedTextureKind::DmaBuf: return "DmaBuf";
        case SharedTextureKind::EGLImage: return "EGLImage";
        case SharedTextureKind::DXGISharedHandle: return "DXGISharedHandle";
        case SharedTextureKind::D3D11Texture2D: return "D3D11Texture2D";
        case SharedTextureKind::IOSurface: return "IOSurface";
    }
    return "Unknown";
}

const char* to_string(SharedFenceKind kind) {
    switch (kind) {
        case SharedFenceKind::None: return "None";
        case SharedFenceKind::SyncFD: return "SyncFD";
        case SharedFenceKind::DXGISharedHandle: return "DXGISharedHandle";
        case SharedFenceKind::MTLSharedEvent: return "MTLSharedEvent";
        case SharedFenceKind::EGLSync: return "EGLSync";
    }
    return "Unknown";
}

bool validate_shared_texture_desc(const SharedTextureDesc& desc, std::string* error) {
    if (desc.width == 0 || desc.height == 0) {
        set_error(error, "shared texture: width and height must be non-zero");
        return false;
    }
    if (desc.width > 16384 || desc.height > 16384) {
        set_error(error, "shared texture: dimensions exceed 16384");
        return false;
    }
    if (bytes_per_pixel(desc.format) == 0) {
        set_error(error, "shared texture: unsupported format (expected RGBA8Unorm, "
                         "BGRA8Unorm or RGBA16Float)");
        return false;
    }
    switch (desc.kind) {
        case SharedTextureKind::DmaBuf: {
            if (desc.drm_format == 0) {
                set_error(error, "shared texture: DMA-BUF requires a non-zero DRM fourcc format");
                return false;
            }
            if (desc.plane_count == 0 || desc.plane_count > 4) {
                set_error(error, "shared texture: DMA-BUF requires 1..4 planes");
                return false;
            }
            const uint64_t min_stride = uint64_t(desc.width) * bytes_per_pixel(desc.format);
            for (uint32_t i = 0; i < desc.plane_count; ++i) {
                const SharedTextureDmaBufPlane& plane = desc.planes[i];
                if (plane.fd < 0) {
                    set_error(error, "shared texture: DMA-BUF plane " +
                                         std::to_string(i) + " has an invalid fd");
                    return false;
                }
                if (plane.stride == 0 || uint64_t(plane.stride) < min_stride) {
                    set_error(error, "shared texture: DMA-BUF plane " +
                                         std::to_string(i) + " stride is smaller than width*bpp");
                    return false;
                }
            }
            break;
        }
        case SharedTextureKind::EGLImage:
        case SharedTextureKind::DXGISharedHandle:
        case SharedTextureKind::D3D11Texture2D:
        case SharedTextureKind::IOSurface:
            if (!desc.native_handle) {
                set_error(error, std::string("shared texture: ") + to_string(desc.kind) +
                                     " requires a non-null native_handle");
                return false;
            }
            break;
        default:
            set_error(error, "shared texture: unknown texture kind");
            return false;
    }
    return validate_fence(desc.fence, error);
}

bool shared_texture_supported(const Device& device, SharedTextureKind kind) {
    auto state = detail::Access::state(device);
    if (!state || !state->device) return false;
    wgpu::FeatureName feature{};
    if (!feature_for_kind(kind, feature)) return false;
    return static_cast<bool>(state->device.HasFeature(feature));
}

bool shared_fence_supported(const Device& device, SharedFenceKind kind) {
    if (kind == SharedFenceKind::None) return true;
    auto state = detail::Access::state(device);
    if (!state || !state->device) return false;
    wgpu::FeatureName feature{};
    if (!feature_for_fence(kind, feature)) return false;
    return static_cast<bool>(state->device.HasFeature(feature));
}

struct SharedTexture::Impl {
    std::shared_ptr<detail::DeviceState> state{};
    wgpu::SharedTextureMemory memory{};
    wgpu::Texture raw_texture{};
    Texture texture{};
    TextureView view{};
    SharedTextureKind kind = SharedTextureKind::DmaBuf;
    TextureFormat format = TextureFormat::RGBA8Unorm;
    uint32_t width = 0;
    uint32_t height = 0;
    bool premultiplied = true;
    SharedFenceDesc fence_desc{};
    wgpu::SharedFence raw_fence{};
    bool fence_consumed = false;
    bool in_access = false;
    std::string error{};
};

SharedTexture::SharedTexture() = default;
SharedTexture::SharedTexture(std::shared_ptr<Impl> impl) : impl_(std::move(impl)) {}
SharedTexture::~SharedTexture() = default;

bool SharedTexture::valid() const {
    return impl_ && impl_->state && impl_->memory && impl_->raw_texture &&
           impl_->texture.valid() && impl_->view.valid();
}
SharedTextureKind SharedTexture::kind() const {
    return impl_ ? impl_->kind : SharedTextureKind::DmaBuf;
}
uint32_t SharedTexture::width() const { return impl_ ? impl_->width : 0; }
uint32_t SharedTexture::height() const { return impl_ ? impl_->height : 0; }
TextureFormat SharedTexture::format() const {
    return impl_ ? impl_->format : TextureFormat::RGBA8Unorm;
}
bool SharedTexture::premultiplied() const { return impl_ ? impl_->premultiplied : true; }
Texture SharedTexture::texture() const { return impl_ ? impl_->texture : Texture{}; }
TextureView SharedTexture::view() const { return impl_ ? impl_->view : TextureView{}; }
bool SharedTexture::in_access() const { return impl_ && impl_->in_access; }
const std::string& SharedTexture::error() const {
    static const std::string empty;
    return impl_ ? impl_->error : empty;
}

bool SharedTexture::begin_access(bool initialized) {
    if (!impl_) return false;
    if (impl_->in_access) return true;
    if (impl_->fence_desc.kind != SharedFenceKind::None && !impl_->raw_fence) {
        std::string err;
        if (!import_fence(impl_->state->device, impl_->fence_desc, impl_->raw_fence, &err)) {
            impl_->error = err;
            return false;
        }
    }
    wgpu::SharedTextureMemoryBeginAccessDescriptor begin{};
    begin.initialized = initialized;
    wgpu::SharedFence fences[1]{};
    uint64_t signaled[1]{};
    if (impl_->fence_desc.kind != SharedFenceKind::None && impl_->raw_fence &&
        !impl_->fence_consumed) {
        fences[0] = impl_->raw_fence;
        begin.fenceCount = 1;
        begin.fences = fences;
        if (impl_->fence_desc.kind == SharedFenceKind::MTLSharedEvent) {
            signaled[0] = impl_->fence_desc.value;
            begin.signaledValueCount = 1;
            begin.signaledValues = signaled;
        }
    }
    const wgpu::Status status = impl_->memory.BeginAccess(impl_->raw_texture, &begin);
    if (status != wgpu::Status::Success) {
        impl_->error = "shared texture: BeginAccess failed";
        return false;
    }
    impl_->fence_consumed = impl_->fence_desc.kind != SharedFenceKind::None;
    impl_->in_access = true;
    impl_->error.clear();
    return true;
}

bool SharedTexture::begin_access(const SharedFenceDesc& fence, bool initialized) {
    if (!impl_) return false;
    impl_->fence_desc = fence;
    impl_->raw_fence = wgpu::SharedFence{};
    impl_->fence_consumed = false;
    return begin_access(initialized);
}

bool SharedTexture::end_access() {
    if (!impl_) return false;
    if (!impl_->in_access) return true;
    wgpu::SharedTextureMemoryEndAccessState end{};
    const wgpu::Status status = impl_->memory.EndAccess(impl_->raw_texture, &end);
    impl_->in_access = false;
    if (status != wgpu::Status::Success) {
        impl_->error = "shared texture: EndAccess failed";
        return false;
    }
    impl_->error.clear();
    return true;
}

SharedTexture Device::import_shared_texture(const SharedTextureDesc& desc,
                                            std::string* error) const {
    if (!valid() || !state_ || !state_->device) {
        set_error(error, "shared texture: device is not valid");
        return {};
    }
    if (!validate_shared_texture_desc(desc, error)) return {};

    wgpu::FeatureName feature{};
    if (!feature_for_kind(desc.kind, feature) ||
        !static_cast<bool>(state_->device.HasFeature(feature))) {
        set_error(error, std::string("shared texture: feature ") + to_string(desc.kind) +
                             " is not enabled on this device");
        return {};
    }

    wgpu::SharedTextureMemoryDescriptor memory_desc{};
    memory_desc.label = "bamboo shared texture";
    wgpu::SharedTextureMemoryDmaBufDescriptor dma{};
    wgpu::SharedTextureMemoryEGLImageDescriptor egl{};
    wgpu::SharedTextureMemoryDXGISharedHandleDescriptor dxgi{};
    wgpu::SharedTextureMemoryIOSurfaceDescriptor iosurface{};
    std::vector<wgpu::SharedTextureMemoryDmaBufPlane> planes;
    switch (desc.kind) {
        case SharedTextureKind::DmaBuf:
            planes.resize(desc.plane_count);
            for (uint32_t i = 0; i < desc.plane_count; ++i) {
                planes[i].fd = desc.planes[i].fd;
                planes[i].offset = desc.planes[i].offset;
                planes[i].stride = desc.planes[i].stride;
            }
            dma.size = {desc.width, desc.height, 1};
            dma.drmFormat = desc.drm_format;
            dma.drmModifier = desc.drm_modifier;
            dma.planeCount = planes.size();
            dma.planes = planes.data();
            memory_desc.nextInChain = &dma;
            break;
        case SharedTextureKind::EGLImage:
            egl.image = desc.native_handle;
            memory_desc.nextInChain = &egl;
            break;
        case SharedTextureKind::DXGISharedHandle:
            dxgi.handle = desc.native_handle;
            dxgi.useKeyedMutex = desc.use_keyed_mutex;
            memory_desc.nextInChain = &dxgi;
            break;
        case SharedTextureKind::D3D11Texture2D:
            set_error(error, "shared texture: D3D11Texture2D has no public Dawn WebGPU "
                             "descriptor in this Dawn build; use DXGISharedHandle");
            return {};
        case SharedTextureKind::IOSurface:
            iosurface.ioSurface = desc.native_handle;
            iosurface.allowStorageBinding = false;
            memory_desc.nextInChain = &iosurface;
            break;
    }

    wgpu::SharedTextureMemory memory = state_->device.ImportSharedTextureMemory(&memory_desc);
    if (!memory) {
        set_error(error, std::string("shared texture: Dawn could not import ") +
                             to_string(desc.kind));
        return {};
    }

    wgpu::SharedTextureMemoryProperties props{};
    if (memory.GetProperties(&props) != wgpu::Status::Success) {
        set_error(error, "shared texture: GetProperties failed");
        return {};
    }
    if (props.size.width == 0 || props.size.height == 0 ||
        props.format == wgpu::TextureFormat::Undefined) {
        set_error(error, "shared texture: imported memory has no usable properties");
        return {};
    }
    if (props.size.width != desc.width || props.size.height != desc.height) {
        set_error(error, "shared texture: imported memory size " +
                             std::to_string(props.size.width) + "x" +
                             std::to_string(props.size.height) + " does not match requested " +
                             std::to_string(desc.width) + "x" + std::to_string(desc.height));
        return {};
    }
    if ((props.usage & wgpu::TextureUsage::TextureBinding) == wgpu::TextureUsage::None) {
        set_error(error, "shared texture: imported memory does not support TextureBinding");
        return {};
    }

    wgpu::TextureDescriptor td{};
    td.label = "bamboo shared texture";
    td.usage = props.usage;
    td.dimension = wgpu::TextureDimension::e2D;
    td.size = props.size;
    td.format = props.format;
    td.mipLevelCount = 1;
    td.sampleCount = 1;
    wgpu::Texture raw_texture = memory.CreateTexture(&td);
    if (!raw_texture) {
        set_error(error, "shared texture: CreateTexture on shared memory failed");
        return {};
    }
    wgpu::TextureView raw_view = raw_texture.CreateView();
    if (!raw_view) {
        set_error(error, "shared texture: CreateView on shared texture failed");
        return {};
    }

    auto impl = std::make_shared<SharedTexture::Impl>();
    impl->state = state_;
    impl->memory = memory;
    impl->raw_texture = raw_texture;
    impl->kind = desc.kind;
    impl->format = detail::from_wgpu(props.format);
    impl->width = props.size.width;
    impl->height = props.size.height;
    impl->premultiplied = desc.premultiplied;
    impl->fence_desc = desc.fence;
    impl->texture = detail::Access::make_texture(
        state_, raw_texture, props.size.width, props.size.height, impl->format,
        uint32_t(props.usage));
    impl->view = detail::Access::make_view(state_, raw_view);
    if (desc.fence.kind != SharedFenceKind::None) {
        std::string fence_error;
        if (!import_fence(state_->device, desc.fence, impl->raw_fence, &fence_error)) {
            set_error(error, fence_error);
            return {};
        }
    }
    return SharedTexture(std::move(impl));
}

} // namespace bamboo::gpu
