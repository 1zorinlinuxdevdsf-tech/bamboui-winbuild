#include "context.hpp"

#include <bamboo/core/bench.hpp>
#include <bamboo/core/log.hpp>
#include <chrono>
#include <cstdint>
#include <string_view>

#include <GLFW/glfw3.h>

#if defined(__linux__)
#include <dlfcn.h>
#elif defined(_WIN32)
#define GLFW_EXPOSE_NATIVE_WIN32
#include <GLFW/glfw3native.h>
#endif

namespace bamboo::gpu {

namespace {

bool request_adapter(wgpu::Instance& instance, wgpu::Adapter& out) {
    wgpu::RequestAdapterOptions options{};
    options.powerPreference = wgpu::PowerPreference::HighPerformance;

    bool done = false;
    auto future = instance.RequestAdapter(
        &options, wgpu::CallbackMode::WaitAnyOnly,
        [&](wgpu::RequestAdapterStatus status, wgpu::Adapter adapter, wgpu::StringView message) {
            if (status == wgpu::RequestAdapterStatus::Success) {
                out = std::move(adapter);
            } else {
                std::string_view text = message;
                BAMBOO_ERROR("WebGPU: no adapter (%d): %.*s", int(status), int(text.size()), text.data());
            }
            done = true;
        });

    instance.WaitAny(future, UINT64_MAX);
    return done && bool(out);
}

} // namespace

bool Context::init_device(bool vsync_) {
    vsync = vsync_;

    // SPIR-V shader sources are an opt-in instance feature in this Dawn build.
    wgpu::InstanceFeatureName features[] = {wgpu::InstanceFeatureName::TimedWaitAny,
                                            wgpu::InstanceFeatureName::ShaderSourceSPIRV};
    wgpu::InstanceLimits limits{};
    limits.timedWaitAnyMaxCount = 16;

    wgpu::InstanceDescriptor instance_desc{};
    instance_desc.requiredFeatureCount = 2;
    instance_desc.requiredFeatures = features;
    instance_desc.requiredLimits = &limits;

    instance = wgpu::CreateInstance(&instance_desc);
    if (!instance) {
        BAMBOO_ERROR("WebGPU: cannot create instance");
        return false;
    }

    if (!request_adapter(instance, adapter)) return false;

    // Device requests are resolved through the instance event loop.
    {
        wgpu::DeviceDescriptor descriptor{};
        descriptor.label = "BamboUI device";
        descriptor.SetUncapturedErrorCallback(
            [](const wgpu::Device&, wgpu::ErrorType type, wgpu::StringView message) {
                std::string_view text = message;
                BAMBOO_ERROR("WebGPU error (%d): %.*s", int(type), int(text.size()), text.data());
            });

        bool done = false;
        auto future = adapter.RequestDevice(
            &descriptor, wgpu::CallbackMode::WaitAnyOnly,
            [&](wgpu::RequestDeviceStatus status, wgpu::Device dev, wgpu::StringView message) {
                if (status == wgpu::RequestDeviceStatus::Success) {
                    device = std::move(dev);
                } else {
                    std::string_view text = message;
                    BAMBOO_ERROR("WebGPU: no device (%d): %.*s", int(status), int(text.size()), text.data());
                }
                done = true;
            });
        instance.WaitAny(future, UINT64_MAX);
        if (!done || !device) return false;
    }

    queue = device.GetQueue();
    return bool(device);
}

bool Context::init(GLFWwindow* window, bool vsync_) {
    return init_device(vsync_) && init_surface(window);
}

bool Context::capture_native(GLFWwindow* window, NativeSurface& out) {
    // GLFW accessors must run on the UI thread; capture handles here, use them
    // on the worker in create_surface().
#if defined(__linux__)
    // GLFW may be built with X11 only, Wayland only, or both. The native
    // accessors are resolved at runtime so BamboUI links against any build.
    using GetDisplayFn = void* (*)();
    using GetX11WindowFn = unsigned long (*)(GLFWwindow*);
    using GetWaylandWindowFn = void* (*)(GLFWwindow*);

    auto* get_x11_display = reinterpret_cast<GetDisplayFn>(dlsym(RTLD_DEFAULT, "glfwGetX11Display"));
    auto* get_x11_window = reinterpret_cast<GetX11WindowFn>(dlsym(RTLD_DEFAULT, "glfwGetX11Window"));
    auto* get_wayland_display =
        reinterpret_cast<GetDisplayFn>(dlsym(RTLD_DEFAULT, "glfwGetWaylandDisplay"));
    auto* get_wayland_window =
        reinterpret_cast<GetWaylandWindowFn>(dlsym(RTLD_DEFAULT, "glfwGetWaylandWindow"));

    if (get_x11_display && get_x11_window && get_x11_display() != nullptr) {
        out.display = get_x11_display();
        out.x11_window = uint64_t(get_x11_window(window));
        out.wayland = false;
    } else if (get_wayland_display && get_wayland_window &&
               get_wayland_display() != nullptr) {
        out.display = get_wayland_display();
        out.handle = get_wayland_window(window);
        out.wayland = true;
    } else {
        BAMBOO_ERROR("WebGPU: no X11/Wayland display available");
        return false;
    }
#elif defined(_WIN32)
    out.display = GetModuleHandle(nullptr);
    out.handle = glfwGetWin32Window(window);
#else
#error "BamboUI: unsupported platform for the Dawn surface"
#endif

    int fb_w = 0, fb_h = 0;
    glfwGetFramebufferSize(window, &fb_w, &fb_h);
    out.width = fb_w > 0 ? fb_w : 1;
    out.height = fb_h > 0 ? fb_h : 1;
    return true;
}

bool Context::create_surface(const NativeSurface& native) {
    // ── Surface ─────────────────────────────────────────────────────────────
    wgpu::SurfaceDescriptor surface_desc{};
#if defined(__linux__)
    wgpu::SurfaceSourceXlibWindow xlib{};
    wgpu::SurfaceSourceWaylandSurface wayland{};
    if (native.wayland) {
        wayland.display = native.display;
        wayland.surface = native.handle;
        surface_desc.nextInChain = &wayland;
    } else {
        xlib.display = native.display;
        xlib.window = native.x11_window;
        surface_desc.nextInChain = &xlib;
    }
#elif defined(_WIN32)
    wgpu::SurfaceSourceWindowsHWND hwnd{};
    hwnd.hinstance = static_cast<HINSTANCE>(native.display);
    hwnd.hwnd = static_cast<HWND>(native.handle);
    surface_desc.nextInChain = &hwnd;
#endif

    surface = instance.CreateSurface(&surface_desc);
    if (!surface) {
        BAMBOO_ERROR("WebGPU: cannot create surface");
        return false;
    }

    wgpu::SurfaceCapabilities caps{};
    if (surface.GetCapabilities(adapter, &caps) != wgpu::Status::Success || caps.formatCount == 0) {
        BAMBOO_ERROR("WebGPU: surface has no formats");
        return false;
    }

    format = caps.formats[0];
    for (size_t i = 0; i < caps.formatCount; ++i) {
        if (caps.formats[i] == wgpu::TextureFormat::BGRA8Unorm) {
            format = caps.formats[i];
            break;
        }
    }

    present_mode = wgpu::PresentMode::Fifo;
    if (std::getenv("BAMBOO_SCROLL_TRACE")) {
        std::fprintf(stderr, "[present] vsync=%d mailbox_available=%d\n", int(vsync),
                     [&] {
                         for (size_t i = 0; i < caps.presentModeCount; ++i) {
                             if (caps.presentModes[i] == wgpu::PresentMode::Mailbox) return 1;
                         }
                         return 0;
                     }());
    }
    if (!vsync) {
        for (size_t i = 0; i < caps.presentModeCount; ++i) {
            if (caps.presentModes[i] == wgpu::PresentMode::Mailbox) {
                present_mode = wgpu::PresentMode::Mailbox;
                break;
            }
        }
    }

    m_initialized = true;
    return configure(native.width, native.height);
}

bool Context::init_surface(GLFWwindow* window) {
    NativeSurface native{};
    return capture_native(window, native) && create_surface(native);
}

bool Context::configure(int w, int h) {
    // The UI thread can reach here from refresh_metrics() while the worker is
    // still creating the surface; it must not touch width/height concurrently.
    if (!m_initialized || !surface || !device) return false;
    if (w <= 0 || h <= 0) return false;
    width = w;
    height = h;

    wgpu::SurfaceConfiguration config{};
    config.device = device;
    config.format = format;
    config.usage = wgpu::TextureUsage::RenderAttachment;
    config.width = uint32_t(w);
    config.height = uint32_t(h);
    config.alphaMode = wgpu::CompositeAlphaMode::Auto;
    config.presentMode = present_mode;

    surface.Configure(&config);
    return true;
}

wgpu::TextureView Context::begin_frame() {
    wgpu::SurfaceTexture current{};
    surface.GetCurrentTexture(&current);

    const auto status = current.status;
    if (status != wgpu::SurfaceGetCurrentTextureStatus::SuccessOptimal &&
        status != wgpu::SurfaceGetCurrentTextureStatus::SuccessSuboptimal) {
        if (status == wgpu::SurfaceGetCurrentTextureStatus::Outdated ||
            status == wgpu::SurfaceGetCurrentTextureStatus::Lost) {
            // Reconfigure on the next frame; the app owns window dimensions.
            BAMBOO_WARN("WebGPU: surface %s, skipping frame", status == wgpu::SurfaceGetCurrentTextureStatus::Outdated ? "outdated" : "lost");
        }
        return nullptr;
    }

    m_view = current.texture.CreateView();
    return m_view;
}

void Context::end_frame() {
    if (!surface) return;
    const auto present_begin = std::chrono::steady_clock::now();
    surface.Present();
    bench::counters().present_ms +=
        std::chrono::duration<double, std::milli>(
            std::chrono::steady_clock::now() - present_begin)
            .count();
    m_view = nullptr;
}

void Context::shutdown() {
    m_view = nullptr;
    m_initialized = false;
    surface = nullptr;
    queue = nullptr;
    device = nullptr;
    adapter = nullptr;
    instance = nullptr;
}

} // namespace bamboo::gpu
