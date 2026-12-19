#include "offscreen.hpp"
#include "vulkan_icd.hpp"

#include <bamboo/core/log.hpp>

#include <algorithm>
#include <cstddef>
#include <string_view>

namespace bamboo::gpu {

namespace {

bool requestAdapter(wgpu::Instance& instance, wgpu::Adapter& out, bool quiet = false) {
    wgpu::RequestAdapterOptions options{};
    options.powerPreference = wgpu::PowerPreference::HighPerformance;

    bool done = false;
    auto future = instance.RequestAdapter(
        &options, wgpu::CallbackMode::WaitAnyOnly,
        [&](wgpu::RequestAdapterStatus status, wgpu::Adapter adapter, wgpu::StringView message) {
            if (status == wgpu::RequestAdapterStatus::Success) {
                out = adapter;
            } else if (!quiet) {
                std::string_view text = message;
                BAMBOO_ERROR("WebGPU offscreen: no adapter (%d): %.*s",
                             int(status), int(text.size()), text.data());
            }
            done = true;
        });
    instance.WaitAny(future, UINT64_MAX);
    return done && bool(out);
}

bool requestDevice(wgpu::Instance& instance, wgpu::Adapter& adapter,
                   wgpu::Device& out, wgpu::Queue& queue) {
    wgpu::DeviceDescriptor descriptor{};
    descriptor.label = "BamboUI offscreen device";
    descriptor.SetUncapturedErrorCallback(
        [](const wgpu::Device&, wgpu::ErrorType type, wgpu::StringView message) {
            std::string_view text = message;
            BAMBOO_ERROR("WebGPU offscreen error (%d): %.*s",
                         int(type), int(text.size()), text.data());
        });

    bool done = false;
    auto future = adapter.RequestDevice(
        &descriptor, wgpu::CallbackMode::WaitAnyOnly,
        [&](wgpu::RequestDeviceStatus status, wgpu::Device device, wgpu::StringView message) {
            if (status == wgpu::RequestDeviceStatus::Success) {
                out = device;
            } else {
                std::string_view text = message;
                BAMBOO_ERROR("WebGPU offscreen: no device (%d): %.*s",
                             int(status), int(text.size()), text.data());
            }
            done = true;
        });
    instance.WaitAny(future, UINT64_MAX);
    if (!done || !out) return false;
    queue = out.GetQueue();
    return true;
}

} // namespace

bool Offscreen::init() {
    wgpu::InstanceFeatureName features[] = {wgpu::InstanceFeatureName::TimedWaitAny};
    wgpu::InstanceLimits limits{};
    limits.timedWaitAnyMaxCount = 16;

    wgpu::InstanceDescriptor descriptor{};
    descriptor.requiredFeatureCount = 1;
    descriptor.requiredFeatures = features;
    descriptor.requiredLimits = &limits;

    bool selectedIcds = false;
    bool haveAdapter = false;
    {
        ScopedVulkanIcdSelection selection;
        selectedIcds = selection.active();
        instance_ = wgpu::CreateInstance(&descriptor);
        if (instance_ && requestAdapter(instance_, adapter_, selectedIcds)) {
            haveAdapter = true;
            if (selectedIcds) {
                wgpu::AdapterInfo info{};
                if (adapter_.GetInfo(&info) != wgpu::Status::Success ||
                    info.backendType != wgpu::BackendType::Vulkan) {
                    haveAdapter = false;
                }
            }
        }
    }
    if (!haveAdapter && selectedIcds) {
        instance_ = nullptr;
        adapter_ = nullptr;
        BAMBOO_WARN("WebGPU offscreen: restricted Vulkan ICD failed, retrying with the full loader");
        instance_ = wgpu::CreateInstance(&descriptor);
        if (!instance_) {
            BAMBOO_ERROR("WebGPU offscreen: cannot create instance");
            return false;
        }
        if (!requestAdapter(instance_, adapter_)) return false;
    } else if (!haveAdapter) {
        if (!instance_) {
            BAMBOO_ERROR("WebGPU offscreen: cannot create instance");
        }
        return false;
    }
    return requestDevice(instance_, adapter_, device_, queue_);
}

bool Offscreen::resize(int width, int height) {
    if (!device_ || width <= 0 || height <= 0) return false;
    if (texture_ && width == width_ && height == height_) return true;

    wgpu::TextureDescriptor descriptor{};
    descriptor.label = "BamboUI UI surface";
    descriptor.size = {uint32_t(width), uint32_t(height), 1};
    descriptor.format = format();
    descriptor.usage = wgpu::TextureUsage::RenderAttachment | wgpu::TextureUsage::CopySrc;

    texture_ = device_.CreateTexture(&descriptor);
    if (!texture_) return false;
    width_ = width;
    height_ = height;
    return true;
}

wgpu::TextureView Offscreen::beginFrame() {
    if (!texture_) return {};
    return texture_.CreateView();
}

std::vector<std::uint8_t> Offscreen::readback() {
    std::vector<std::uint8_t> empty;
    if (!texture_ || width_ <= 0 || height_ <= 0) return empty;

    const uint64_t bytesPerRow = ((uint64_t(width_) * 4u + 255u) / 256u) * 256u;
    const uint64_t bufferSize = bytesPerRow * uint64_t(height_);

    wgpu::BufferDescriptor bufferDescriptor{};
    bufferDescriptor.size = bufferSize;
    bufferDescriptor.usage = wgpu::BufferUsage::CopyDst | wgpu::BufferUsage::MapRead;
    wgpu::Buffer buffer = device_.CreateBuffer(&bufferDescriptor);
    if (!buffer) return empty;

    wgpu::CommandEncoder encoder = device_.CreateCommandEncoder();
    wgpu::TexelCopyTextureInfo source{};
    source.texture = texture_;
    wgpu::TexelCopyBufferInfo destination{};
    destination.buffer = buffer;
    destination.layout.bytesPerRow = bytesPerRow;
    destination.layout.rowsPerImage = uint32_t(height_);
    wgpu::Extent3D copySize{uint32_t(width_), uint32_t(height_), 1};
    encoder.CopyTextureToBuffer(&source, &destination, &copySize);

    wgpu::CommandBuffer commands = encoder.Finish();
    queue_.Submit(1, &commands);

    bool done = false;
    bool ok = false;
    auto future = buffer.MapAsync(
        wgpu::MapMode::Read, 0, bufferSize, wgpu::CallbackMode::WaitAnyOnly,
        [&](wgpu::MapAsyncStatus status, wgpu::StringView message) {
            ok = status == wgpu::MapAsyncStatus::Success;
            if (!ok) {
                std::string_view text = message;
                BAMBOO_ERROR("WebGPU offscreen: readback failed: %.*s",
                             int(text.size()), text.data());
            }
            done = true;
        });
    instance_.WaitAny(future, UINT64_MAX);
    if (!done || !ok) return empty;

    std::vector<std::uint8_t> bgra(static_cast<size_t>(bufferSize));
    if (buffer.ReadMappedRange(0, bgra.data(), bufferSize) != wgpu::Status::Success) {
        buffer.Unmap();
        return empty;
    }
    const std::uint8_t* pixels = bgra.data();
    std::vector<std::uint8_t> rgba(size_t(width_) * size_t(height_) * 4u);
    for (int y = 0; y < height_; ++y) {
        const std::uint8_t* row = pixels + uint64_t(y) * bytesPerRow;
        std::uint8_t* out = rgba.data() + size_t(y) * size_t(width_) * 4u;
        for (int x = 0; x < width_; ++x) {
            out[x * 4 + 0] = row[x * 4 + 2]; // B -> R
            out[x * 4 + 1] = row[x * 4 + 1];
            out[x * 4 + 2] = row[x * 4 + 0]; // R -> B
            out[x * 4 + 3] = row[x * 4 + 3];
        }
    }
    buffer.Unmap();
    return rgba;
}

void Offscreen::shutdown() {
    texture_ = nullptr;
    queue_ = nullptr;
    device_ = nullptr;
    adapter_ = nullptr;
    instance_ = nullptr;
    width_ = height_ = 0;
}

} // namespace bamboo::gpu
