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
// Host-side NativeSurface: owns one plugin instance, a double-buffered frame
// mailbox, input forwarding and the CustomPaintSource bridge into the retained
// renderer. All plugin state stays behind the C ABI; this header never exposes
// Dawn/wgpu or plugin C++ types.

#include <bamboo/native/NativeModule.hpp>
#include <bamboo/native/native_surface_c.h>
#include <bamboo/ui/custom_paint.hpp>

#include <atomic>
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <string_view>

namespace bamboo {

namespace canvas { class Canvas2D; }
namespace gpu {
class Device;
class CommandEncoder;
class OffscreenTarget;
struct SharedTextureDesc;
} // namespace gpu

namespace native {

struct NativeSurfaceOptions {
    // Auto resolves to the first supported mode in this order:
    // Pixels, Primitive vectors, SharedTexture, GpuCommands.
    NativeSurfaceMode mode = NativeSurfaceMode::Auto;
    uint32_t width = 320;
    uint32_t height = 180;
    float scale = 1.0f;
    // > 0 asks the renderer to repaint at this cadence. 0 is static: the
    // plugin updates content by calling host->invalidate() or host->wake().
    float paint_hz = 0.0f;
    bool paused = false;
    bool visible = true;
    bool focused = false;
    // Passed to the plugin in config.flags. Frame.premultiplied is still the
    // authoritative per-frame alpha flag.
    bool premultiplied = true;
    // Optional NUL-terminated free-form plugin options string.
    std::string options_json{};
};

struct NativePixelFrameView {
    const uint8_t* pixels = nullptr;
    uint32_t width = 0;
    uint32_t height = 0;
    uint32_t bytes_per_row = 0;
    uint32_t pixel_format = BAMBOO_NATIVE_PIXEL_RGBA8_UNORM;
    bool premultiplied = false;
};

class NativeSurface final : public CustomPaintSource,
                            public std::enable_shared_from_this<NativeSurface> {
public:
    ~NativeSurface() override;
    NativeSurface(const NativeSurface&) = delete;
    NativeSurface& operator=(const NativeSurface&) = delete;

    // Loads no library itself: pass a valid NativeModule. The chosen mode is
    // validated against metadata.supported_modes; invalid options/config or a
    // plugin create failure return null and fill error.
    [[nodiscard]] static std::shared_ptr<NativeSurface> create(
        std::shared_ptr<NativeModule> module,
        const NativeSurfaceOptions& options = {},
        std::string* error = nullptr);

    // ── CustomPaintSource ──────────────────────────────────────────────────
    [[nodiscard]] CustomPaintKind kind() const override {
        return CustomPaintKind::NativeSurface;
    }
    [[nodiscard]] uint64_t content_signature(double now_seconds) const override;
    [[nodiscard]] float paint_hz() const override;
    [[nodiscard]] bool animated() const override;
    [[nodiscard]] bool uses_pointer() const override { return false; }
    void prepare(double now_seconds) const override;
    void frame_complete(double now_seconds) const override;
    [[nodiscard]] bool failed() const override;
    [[nodiscard]] const std::string& error() const override;

    // ── Lifecycle / properties ─────────────────────────────────────────────
    void resize(uint32_t width, uint32_t height);
    void set_scale(float scale);
    // Calls into the plugin (focus_changed is forwarded); bumps generation.
    void set_focus(bool focused);
    void set_visible(bool visible);
    void set_paused(bool paused);
    void set_paint_hz(float hz);
    // Invoked by host->wake()/invalidate() and by input forwarding. Usually
    // wired to Ui::request_repaint() by the app. The callback runs synchronously
    // on the thread that triggered it; a plugin that invalidates from a worker
    // thread needs a thread-safe callback that posts to the UI loop (or drive
    // repaint with paint_hz instead).
    void set_repaint_callback(std::function<void()> callback);
    // Bumps the invalidation generation and invokes the repaint callback.
    void request_invalidate();
    [[nodiscard]] uint64_t invalidation_generation() const;

    [[nodiscard]] NativeSurfaceMode mode() const;
    [[nodiscard]] NativeSurfaceMode frame_mode() const;
    [[nodiscard]] uint32_t width() const;
    [[nodiscard]] uint32_t height() const;
    [[nodiscard]] float scale() const;
    [[nodiscard]] bool paused() const;
    [[nodiscard]] bool visible() const;
    [[nodiscard]] bool focused() const;
    [[nodiscard]] const ModuleMetadata& metadata() const;
    [[nodiscard]] std::shared_ptr<NativeModule> module() const;

    // When SHARED_TEXTURE is unsupported on the active GPU, the renderer calls
    // this once if the plugin also supports Pixels; the next prepare asks the
    // plugin for a Pixels frame. Returns true when the plugin supports Pixels.
    bool fallback_to_pixels() const;

    // ── Renderer plumbing (host-owned, no plugin vtable crosses) ───────────
    [[nodiscard]] uint64_t frame_serial() const;
    [[nodiscard]] bool premultiplied() const;
    [[nodiscard]] const NativePixelFrameView& pixel_frame() const;
    [[nodiscard]] bool has_shared_texture() const;
    [[nodiscard]] const gpu::SharedTextureDesc& shared_texture() const;
    [[nodiscard]] const canvas::Canvas2D* primitives_canvas() const;
    // Invokes api->render_gpu with one host-owned encoder/target. The C GPU
    // function table is valid only during this call.
    bool render_gpu(const gpu::Device& device, gpu::CommandEncoder& encoder,
                    const gpu::OffscreenTarget& target, uint32_t target_width,
                    uint32_t target_height, double now_seconds,
                    std::string* error = nullptr) const;

    // ── Input forwarding (local logical px from the node top-left) ─────────
    bool pointer_move(float x, float y, uint32_t buttons = 0, uint32_t mods = 0);
    bool pointer_button(float x, float y, uint32_t button, uint32_t action,
                        uint32_t mods = 0);
    bool pointer_down(float x, float y, uint32_t button = 0, uint32_t mods = 0);
    bool pointer_up(float x, float y, uint32_t button = 0, uint32_t mods = 0);
    bool wheel(float dx, float dy, uint32_t mods = 0);
    bool key(int key, int action, int mods);
    bool char_input(uint32_t codepoint);
    bool ime_commit(std::string_view text);
    bool ime_preedit(std::string_view text, uint32_t cursor = 0);

private:
    struct Impl;
    explicit NativeSurface(std::shared_ptr<Impl> impl);
    std::shared_ptr<Impl> m_impl{};
};

} // namespace native
} // namespace bamboo
