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
#include <dawn/webgpu_cpp.h>
#include <cstdint>

struct GLFWwindow;

namespace bamboo::gpu {

// Thin WebGPU (Dawn) context: instance → adapter → device → surface.
// The rest of BamboUI only sees logical pixels; this layer owns the swapchain.
class Context {
public:
    // Native handles are read from GLFW on the UI thread, then handed to the
    // worker so the whole Dawn init (device + surface + pipelines) stays off
    // the first-frame path. GLFW itself is never called from the worker.
    struct NativeSurface {
        void* display = nullptr;
        void* handle = nullptr;
        uint64_t x11_window = 0;
        bool wayland = false;
        int width = 1;
        int height = 1;
    };

    bool init(GLFWwindow* window, bool vsync);
    // Device half: no window, no GLFW calls.
    bool init_device(bool vsync);
    // Called on the UI thread: only GLFW accessors, no Dawn objects.
    bool capture_native(GLFWwindow* window, NativeSurface& out);
    // Called on the worker: owns every Dawn surface call.
    bool create_surface(const NativeSurface& native);
    // Convenience for hosts that init on a single thread.
    bool init_surface(GLFWwindow* window);
    bool configure(int width, int height);
    void shutdown();

    wgpu::TextureView begin_frame();
    void end_frame();
    // Texture backing the current frame (same drawable as begin_frame's view).
    // Effects copy small backdrop regions from it instead of rendering the
    // whole frame into an offscreen scene target and blitting it back.
    [[nodiscard]] wgpu::Texture current_texture() const { return m_current_texture; }

    [[nodiscard]] bool valid() const { return bool(device); }

    wgpu::Instance instance;
    wgpu::Adapter adapter;
    wgpu::Device device;
    wgpu::Queue queue;
    wgpu::Surface surface;
    wgpu::TextureFormat format = wgpu::TextureFormat::BGRA8Unorm;
    wgpu::PresentMode present_mode = wgpu::PresentMode::Fifo;
    // What the swapchain image actually supports (configured conditionally).
    wgpu::TextureUsage surface_usage =
        wgpu::TextureUsage::RenderAttachment | wgpu::TextureUsage::CopySrc;

    int width = 0;
    int height = 0;
    bool vsync = true;

private:
    // Guards configure() until the worker has a surface; the UI thread still
    // calls refresh_metrics() while the worker is creating one.
    bool m_initialized = false;
    wgpu::TextureView m_view;
    wgpu::Texture m_current_texture;
};

} // namespace bamboo::gpu
