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

// Native Surface tests: module loading/errors, plugin metadata, PIXELS and
// PRIMITIVES frames, input/IME/focus forwarding, invalidation generations,
// lifecycle/fallback, component attach and headless GPU_COMMANDS readback.

#include <bamboo/canvas/Canvas2D.hpp>
#include <bamboo/components/native_surface/NativeSurfaceApi.hpp>
#include <bamboo/core/frame.hpp>
#include <bamboo/gpu/CommandEncoder.hpp>
#include <bamboo/gpu/Device.hpp>
#include <bamboo/gpu/OffscreenTarget.hpp>
#include <bamboo/gpu/SharedTexture.hpp>
#include <bamboo/native/NativeModule.hpp>
#include <bamboo/native/NativeSurface.hpp>
#include <bamboo/ui/custom_paint.hpp>
#include <bamboo/ui/layout.hpp>
#include <bamboo/ui/theme.hpp>

#include "gpu/bridge.hpp"
#include "render/renderer.hpp"

#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

#ifndef BAMBOO_NATIVE_TEST_PLUGIN
#error "BAMBOO_NATIVE_TEST_PLUGIN must be defined by CMake"
#endif
#ifndef BAMBOO_NATIVE_BAD_PLUGIN
#error "BAMBOO_NATIVE_BAD_PLUGIN must be defined by CMake"
#endif

namespace {
int g_failures = 0;
void check(bool ok, const char* what) {
    if (!ok) {
        ++g_failures;
        std::printf("FAIL: %s\n", what);
    }
}

bool near(float a, float b, float eps = 1.0f) { return std::fabs(a - b) <= eps; }

std::string canvas_text(const bamboo::canvas::Canvas2D& canvas) {
    for (const auto& prim : canvas.primitives()) {
        if (prim.kind == bamboo::canvas::PrimitiveKind::Text) return prim.text;
    }
    return {};
}
} // namespace

int main() {
    using namespace bamboo;
    using namespace bamboo::native;

    // ── Module loading, metadata and errors ────────────────────────────────
    std::string error;
    check(!NativeModule::load("", &error), "empty module path rejected");
    check(!error.empty(), "empty module path has error");
    error.clear();
    check(!NativeModule::load("/definitely/not/here/plugin.so", &error),
          "missing plugin path rejected");
    check(error.find("cannot load") != std::string::npos, "missing plugin error is clear");

    error.clear();
    check(!NativeModule::load(BAMBOO_NATIVE_BAD_PLUGIN, &error),
          "ABI-mismatched plugin rejected");
    check(error.find("ABI") != std::string::npos, "ABI error mentions mismatch");

    auto module = NativeModule::load(BAMBOO_NATIVE_TEST_PLUGIN, &error);
    check(module != nullptr && module->valid(), "test plugin loads");
    if (!module || !module->valid()) {
        std::printf("native surface tests: %d failure(s)\n", g_failures);
        return 1;
    }
    check(module->metadata().id == "test_native_plugin", "metadata id");
    check(module->metadata().name == "Native Surface Test Plugin", "metadata name");
    check(module->metadata().version == "1.2.3", "metadata version");
    check(module->metadata().api_version == BAMBOO_NATIVE_ABI_VERSION, "metadata api version");
    check(module->metadata().supports(NativeSurfaceMode::Pixels) &&
              module->metadata().supports(NativeSurfaceMode::SharedTexture) &&
              module->metadata().supports(NativeSurfaceMode::Primitives) &&
              module->metadata().supports(NativeSurfaceMode::GpuCommands),
          "metadata declares all four modes");
    check(module->plugin_api() != nullptr, "plugin API table resolved");
    check(module->plugin_api()->struct_size == sizeof(bamboo_native_plugin_api),
          "plugin API struct_size matches ABI");

    // Surface create errors.
    check(!NativeSurface::create(nullptr, {}, &error), "create with null module rejected");
    error.clear();
    {
        NativeSurfaceOptions bad;
        bad.mode = NativeSurfaceMode::Pixels;
        bad.scale = 0.0f;
        check(!NativeSurface::create(module, bad, &error), "invalid scale rejected");
        check(error.find("scale") != std::string::npos, "scale error is clear");
        bad = NativeSurfaceOptions{};
        bad.width = 99999;
        check(!NativeSurface::create(module, bad, &error), "oversized surface rejected");
        bad = NativeSurfaceOptions{};
        bad.paint_hz = -2.0f;
        check(!NativeSurface::create(module, bad, &error), "negative paint_hz rejected");
    }

    // ── PIXELS frame ───────────────────────────────────────────────────────
    {
        NativeSurfaceOptions options;
        options.mode = NativeSurfaceMode::Pixels;
        options.width = 16;
        options.height = 8;
        options.scale = 1.0f;
        auto surface = NativeSurface::create(module, options, &error);
        check(surface != nullptr, "PIXELS surface creates");
        if (surface) {
            check(surface->kind() == CustomPaintKind::NativeSurface, "custom paint kind");
            check(surface->mode() == NativeSurfaceMode::Pixels, "mode is Pixels");
            int repaints = 0;
            surface->set_repaint_callback([&repaints]() { ++repaints; });
            surface->prepare(0.0);
            check(!surface->failed(), "pixels frame succeeds");
            check(surface->frame_mode() == NativeSurfaceMode::Pixels, "frame mode Pixels");
            const NativePixelFrameView& pf = surface->pixel_frame();
            check(pf.pixels != nullptr, "pixels pointer present");
            check(pf.width == 16 && pf.height == 8, "pixels dimensions");
            check(pf.bytes_per_row == 64, "pixels bytes_per_row");
            check(pf.pixel_format == BAMBOO_NATIVE_PIXEL_RGBA8_UNORM, "pixels RGBA8");
            check(pf.premultiplied, "pixels premultiplied flag");
            if (pf.pixels) {
                const uint8_t* p = pf.pixels;
                check(p[0] == 8, "first pixel red encodes frame serial");
                check(p[1] == 0, "first pixel green encodes y");
                check(p[2] == 0, "first pixel blue encodes input count");
                check(p[3] == 255, "first pixel alpha");
                const uint8_t* p10 = pf.pixels + (size_t(1) * 16 + 1) * 4;
                check(p10[0] == uint8_t(16 + 8), "second pixel red encodes x + serial");
                check(p10[1] == 24, "second pixel green encodes y");
            }
            const uint64_t sig1 = surface->content_signature(0.0);
            const uint64_t serial1 = surface->frame_serial();
            surface->prepare(0.0); // same token: no new paint call
            check(surface->frame_serial() == serial1, "prepare twice in same frame is idempotent");
            surface->frame_complete(0.0);
            surface->request_invalidate();
            check(repaints == 1, "request_invalidate invokes repaint callback");
            check(surface->invalidation_generation() == 2, "generation increments");
            surface->prepare(0.0);
            check(surface->frame_serial() == serial1 + 1, "invalidation acquires a new frame");
            check(surface->content_signature(0.0) != sig1, "signature changes after invalidation");
            const NativePixelFrameView& pf2 = surface->pixel_frame();
            check(pf2.pixels && pf2.pixels[0] == 16, "second frame encodes serial 2");
            surface->frame_complete(0.0);

            // Resize propagates to the next frame request.
            surface->resize(24, 12);
            surface->prepare(0.0);
            check(surface->width() == 24 && surface->height() == 12, "resize updates size");
            check(surface->pixel_frame().width == 24 && surface->pixel_frame().height == 12,
                  "resized pixels frame follows request");
            surface->frame_complete(0.0);
        }
    }

    // ── PRIMITIVES frame + input/IME/focus forwarding ──────────────────────
    std::shared_ptr<NativeSurface> primitive_surface;
    {
        NativeSurfaceOptions options;
        options.mode = NativeSurfaceMode::Primitives;
        options.width = 96;
        options.height = 64;
        auto surface = NativeSurface::create(module, options, &error);
        check(surface != nullptr, "PRIMITIVES surface creates");
        if (surface) {
            primitive_surface = surface;
            int repaints = 0;
            surface->set_repaint_callback([&repaints]() { ++repaints; });
            surface->prepare(0.0);
            check(!surface->failed(), "primitives frame succeeds");
            check(surface->frame_mode() == NativeSurfaceMode::Primitives,
                  "frame mode Primitives");
            const canvas::Canvas2D* canvas = surface->primitives_canvas();
            check(canvas != nullptr, "primitives canvas present");
            if (canvas) {
                const auto& prims = canvas->primitives();
                check(prims.size() >= 8, "primitives converted into Canvas2D");
                bool saw_rect = false, saw_round = false, saw_ellipse = false;
                bool saw_line = false, saw_polygon = false, saw_polyline = false;
                bool saw_text = false;
                for (const auto& prim : prims) {
                    saw_rect |= prim.kind == canvas::PrimitiveKind::Rect;
                    saw_round |= prim.kind == canvas::PrimitiveKind::RoundRect;
                    saw_ellipse |= prim.kind == canvas::PrimitiveKind::Ellipse;
                    saw_line |= prim.kind == canvas::PrimitiveKind::Line;
                    saw_polygon |= prim.kind == canvas::PrimitiveKind::Polygon;
                    saw_polyline |= prim.kind == canvas::PrimitiveKind::Polyline;
                    saw_text |= prim.kind == canvas::PrimitiveKind::Text;
                }
                check(saw_rect && saw_round && saw_ellipse && saw_line &&
                          saw_polygon && saw_polyline && saw_text,
                      "every primitive kind is represented");
                if (!prims.empty()) {
                    const auto& rect = prims[0];
                    check(rect.has_fill && near(rect.opacity, 0.5f, 0.01f),
                          "rect fill and opacity preserved");
                    check(rect.has_clip && near(rect.clip.x, 8.0f) &&
                              near(rect.clip.w, 48.0f),
                          "per-primitive clip preserved");
                    check(near(rect.rect.x, 4.0f) && near(rect.rect.w, 56.0f),
                          "rect geometry preserved");
                }
                for (const auto& prim : prims) {
                    if (prim.kind == canvas::PrimitiveKind::Text) {
                        check(prim.text.find("native hits=") != std::string::npos,
                              "text primitive carries content");
                        check(near(prim.font_size, 14.0f), "text font size preserved");
                        check(prim.bold, "text bold preserved");
                        check(prim.text_align == canvas::CanvasTextAlign::Center,
                              "text align preserved");
                    }
                }
                check(canvas_text(*canvas).find("released=0") != std::string::npos,
                      "initial released counter is zero");
            }
            const uint64_t serial_before = surface->frame_serial();
            surface->frame_complete(0.0);

            // Input forwarding: every event reaches the plugin and bumps gen.
            const uint64_t gen_before = surface->invalidation_generation();
            check(surface->pointer_move(3.0f, 4.0f, 1, 2), "pointer_move forwarded");
            check(surface->pointer_down(5.0f, 6.0f, 0, 0), "pointer_down forwarded");
            check(surface->pointer_up(5.0f, 6.0f, 0, 0), "pointer_up forwarded");
            check(surface->wheel(0.0f, -1.0f, 0), "wheel forwarded");
            check(surface->key(65, 1, 0), "key forwarded");
            check(surface->char_input('A'), "char forwarded");
            surface->set_focus(true);
            check(surface->focused(), "focused state updated");
            check(surface->ime_commit("hello"), "ime_commit forwarded");
            check(surface->ime_preedit("hel", 3), "ime_preedit forwarded");
            check(surface->invalidation_generation() > gen_before,
                  "input events bump invalidation generation");
            check(repaints >= 8, "input events wake repaint callback");
            surface->prepare(0.0);
            check(surface->frame_serial() > serial_before, "input triggers new paint frame");
            const canvas::Canvas2D* canvas2 = surface->primitives_canvas();
            check(canvas2 != nullptr, "canvas still present after input");
            if (canvas2) {
                const std::string text = canvas_text(*canvas2);
                check(text.find("native hits=9") != std::string::npos,
                      "plugin observed all forwarded inputs");
                check(text.find("released=1") != std::string::npos,
                      "plugin frame release was called after frame_complete");
                check(text.find("focus=1") != std::string::npos,
                      "focus event forwarded to plugin");
            }
            surface->frame_complete(0.0);

            // Animation cadence / pause.
            surface->set_paint_hz(30.0f);
            check(surface->animated(), "paint_hz enables animation");
            check(near(surface->paint_hz(), 30.0f), "paint_hz accessor");
            surface->set_paused(true);
            check(!surface->animated(), "pause disables animation");
            surface->set_paused(false);
            surface->prepare(1.0);
            const uint64_t tick_serial = surface->frame_serial();
            surface->prepare(1.0);
            check(surface->frame_serial() == tick_serial, "same tick does not repaint");
            surface->prepare(1.0 + 1.0 / 30.0);
            check(surface->frame_serial() == tick_serial + 1, "next tick repaints");
            surface->frame_complete(0.0);
            surface->set_paint_hz(0.0f);
            surface->set_paused(true);
            surface->set_visible(false);
            check(surface->paused() && !surface->visible(), "paused/visible state updated");
            surface->set_visible(true);
            surface->set_paused(false);
        }
    }

    // ── SHARED_TEXTURE descriptor acquisition and fallback ─────────────────
    if (primitive_surface) {
        check(primitive_surface->fallback_to_pixels(), "fallback to pixels when supported");
        check(primitive_surface->mode() == NativeSurfaceMode::Pixels,
              "fallback switches desired mode");
        primitive_surface->prepare(2.0);
        check(primitive_surface->frame_mode() == NativeSurfaceMode::Pixels,
              "plugin answers pixels request after fallback");
        primitive_surface->frame_complete(2.0);
    }
    {
        NativeSurfaceOptions options;
        options.mode = NativeSurfaceMode::SharedTexture;
        options.width = 16;
        options.height = 8;
        auto surface = NativeSurface::create(module, options, &error);
        check(surface != nullptr, "SHARED_TEXTURE surface creates");
        if (surface) {
            surface->prepare(0.0);
            check(!surface->failed(), "shared frame descriptor accepted");
            check(surface->frame_mode() == NativeSurfaceMode::SharedTexture,
                  "frame mode SharedTexture");
            check(surface->has_shared_texture(), "has_shared_texture true");
            const gpu::SharedTextureDesc& desc = surface->shared_texture();
            check(desc.kind == gpu::SharedTextureKind::EGLImage, "shared kind EGLImage");
            check(desc.width == 16 && desc.height == 8, "shared dimensions");
            check(desc.format == gpu::TextureFormat::RGBA8Unorm, "shared format");
            check(desc.premultiplied, "shared premultiplied");
            surface->frame_complete(0.0);
        }
    }

    // ── Component attach + registry chrome ─────────────────────────────────
    {
        Frame frame;
        frame.begin(640.0f, 480.0f, 1);
        bamboo::detail::set_frame(&frame);
        auto surface = NativeSurface::create(module, NativeSurfaceOptions{}, &error);
        check(surface != nullptr, "auto surface creates");
        native_surface::NativeSurfaceProps props;
        props.width = 200;
        props.height = 120;
        props.radius = 12;
        props.opacity = 0.75f;
        Element with_surface = native_surface::build(props, surface);
        check(with_surface.valid(), "component build with surface valid");
        if (with_surface.valid() && surface) {
            const Node& node = frame.node(with_surface.id());
            check(node.custom_paint && node.custom_paint->kind() == CustomPaintKind::NativeSurface,
                  "component attaches NativeSurface custom paint");
            check(node.focusable, "component marks node focusable");
            check(!node.key.empty(), "component assigns stable key");
            check(node.on_pointer_down && node.on_pointer_move && node.on_pointer_up,
                  "pointer callbacks wired");
            check(node.on_wheel && node.on_key && node.on_char, "key/wheel callbacks wired");
            check(node.ime_state && node.ime_state->on_commit, "IME commit hook wired");
            check(static_cast<bool>(node.on_layout), "layout resize hook wired");
        }
        Element chrome = native_surface::build(props, nullptr);
        check(chrome.valid(), "component chrome build valid");
        if (chrome.valid()) {
            const Node& node = frame.node(chrome.id());
            check(node.children.size() == 1, "chrome has placeholder label child");
            check(!node.custom_paint, "chrome has no custom paint");
        }
    }

    // ── GPU_COMMANDS offscreen render (skips without a GPU) ────────────────
    {
        std::string device_error;
        auto device = gpu::Device::create_headless({}, &device_error);
        if (!device || !device->valid()) {
            std::printf("SKIP GPU_COMMANDS: no headless device (%s)\n", device_error.c_str());
        } else {
            NativeSurfaceOptions options;
            options.mode = NativeSurfaceMode::GpuCommands;
            options.width = 32;
            options.height = 32;
            auto surface = NativeSurface::create(module, options, &error);
            check(surface != nullptr, "GPU_COMMANDS surface creates");
            if (surface) {
                surface->prepare(0.0);
                check(!surface->failed(), "GPU_COMMANDS frame succeeds");
                check(surface->frame_mode() == NativeSurfaceMode::GpuCommands,
                      "frame mode GpuCommands");
                gpu::OffscreenTarget target = device->create_offscreen_target(
                    32, 32, gpu::TextureFormat::RGBA8Unorm, false);
                check(target.valid(), "offscreen target created");
                auto encoder = device->create_command_encoder();
                check(encoder != nullptr, "command encoder created");
                std::string gpu_error;
                const bool rendered = encoder && surface->render_gpu(
                    *device, *encoder, target, 32, 32, 0.0, &gpu_error);
                check(rendered, "render_gpu callback succeeded");
                if (!rendered) std::printf("  render_gpu error: %s\n", gpu_error.c_str());
                if (rendered && encoder) {
                    device->submit(*encoder);
                    auto pixels = device->read_pixels(target.color_texture());
                    check(pixels.size() == 32u * 32u * 4u, "GPU target readback size");
                    if (pixels.size() >= 4) {
                        const size_t center = (size_t(16) * 32 + 16) * 4;
                        check(pixels[center + 0] >= 250 && pixels[center + 1] >= 60 &&
                                  pixels[center + 1] <= 68 && pixels[center + 2] >= 122 &&
                                  pixels[center + 2] <= 134 && pixels[center + 3] >= 250,
                              "GPU_COMMANDS plugin drew expected color");
                    }
                }
                surface->frame_complete(0.0);
            }

            // Full renderer integration: PIXELS upload, GPU_COMMANDS pass and
            // PRIMITIVES conversion all composite through SurfaceInstance.
            auto render_surface = [&](std::shared_ptr<NativeSurface> surface, int w,
                                      int h, std::vector<uint8_t>& out_pixels) -> bool {
                Frame frame;
                frame.begin(float(w), float(h), 1);
                bamboo::detail::set_frame(&frame);
                Element node = div().w(px(float(w))).h(px(float(h)));
                native_surface::attach(node, surface);
                frame.append(frame.root(), node.id());
                layout::compute(frame, frame.root(), float(w), float(h), 1.0f);
                render::Renderer renderer;
                const bool init_ok = renderer.init(
                    gpu::bridge::device(*device), gpu::bridge::queue(*device),
                    wgpu::TextureFormat::RGBA8Unorm);
                if (!init_ok) {
                    bamboo::detail::set_frame(nullptr);
                    return false;
                }
                gpu::OffscreenTarget target = device->create_offscreen_target(
                    uint32_t(w), uint32_t(h), gpu::TextureFormat::RGBA8Unorm, false);
                if (!target.valid()) {
                    bamboo::detail::set_frame(nullptr);
                    return false;
                }
                renderer.render(frame, Theme::dark(),
                                gpu::bridge::view(target.color_view()),
                                gpu::bridge::texture(target.color_texture()), 1.0f,
                                0.0, false);
                out_pixels = device->read_pixels(target.color_texture());
                bamboo::detail::set_frame(nullptr);
                return out_pixels.size() == size_t(w) * size_t(h) * 4u;
            };

            {
                NativeSurfaceOptions pixel_options;
                pixel_options.mode = NativeSurfaceMode::Pixels;
                pixel_options.width = 64;
                pixel_options.height = 64;
                auto pixel_surface = NativeSurface::create(module, pixel_options, &error);
                check(pixel_surface != nullptr, "PIXELS renderer surface creates");
                std::vector<uint8_t> px;
                if (pixel_surface && render_surface(pixel_surface, 64, 64, px)) {
                    const size_t at = (size_t(4) * 64 + 8) * 4;
                    check(px[at + 0] > 100 && px[at + 1] > 60 && px[at + 3] > 200,
                          "PIXELS frame uploaded and composited by renderer");
                } else {
                    std::printf("SKIP PIXELS renderer integration\n");
                }
            }
            {
                NativeSurfaceOptions prim_options;
                prim_options.mode = NativeSurfaceMode::Primitives;
                prim_options.width = 64;
                prim_options.height = 64;
                auto prim_surface = NativeSurface::create(module, prim_options, &error);
                check(prim_surface != nullptr, "PRIMITIVES renderer surface creates");
                std::vector<uint8_t> px;
                if (prim_surface && render_surface(prim_surface, 64, 64, px)) {
                    const size_t at = (size_t(24) * 64 + 32) * 4;
                    const size_t red_at = (size_t(10) * 64 + 10) * 4;
                    check(px[at + 0] > 90 && px[at + 2] > 90,
                          "PRIMITIVES frame painted by Canvas2D batches (polygon)");
                    check(px[red_at + 0] > 90,
                          "PRIMITIVES frame painted by Canvas2D batches (clipped rect)");
                } else {
                    std::printf("SKIP PRIMITIVES renderer integration\n");
                }
            }
            {
                NativeSurfaceOptions gpu_options;
                gpu_options.mode = NativeSurfaceMode::GpuCommands;
                gpu_options.width = 32;
                gpu_options.height = 32;
                auto gpu_surface = NativeSurface::create(module, gpu_options, &error);
                check(gpu_surface != nullptr, "GPU_COMMANDS renderer surface creates");
                std::vector<uint8_t> px;
                if (gpu_surface && render_surface(gpu_surface, 32, 32, px)) {
                    const size_t at = (size_t(16) * 32 + 16) * 4;
                    check(px[at + 0] > 240 && px[at + 1] > 50 && px[at + 1] < 80 &&
                              px[at + 2] > 110 && px[at + 2] < 145 && px[at + 3] > 240,
                          "GPU_COMMANDS target composited by renderer");
                } else {
                    std::printf("SKIP GPU_COMMANDS renderer integration\n");
                }
            }
        }
    }

    // ── Safe module unload while a surface is alive ────────────────────────
    {
        auto temp_module = NativeModule::load(BAMBOO_NATIVE_TEST_PLUGIN, &error);
        check(temp_module != nullptr, "second module load works");
        if (temp_module) {
            auto surface = NativeSurface::create(temp_module, {}, &error);
            check(surface != nullptr, "surface over second module creates");
            temp_module->unload();
            check(!temp_module->valid(), "module handle reports unloaded");
            if (surface) {
                surface->prepare(0.0);
                check(!surface->failed(), "surface survives module unload");
                surface->frame_complete(0.0);
            }
        }
    }

    std::printf("native surface tests: %d failure(s)\n", g_failures);
    return g_failures == 0 ? 0 : 1;
}
