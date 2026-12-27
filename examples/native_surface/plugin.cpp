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

// Example native surface plugin: draws an animated rounded panel and text
// through PRIMITIVES, or a gradient through PIXELS, using only the C ABI.

#include <bamboo/native/native_surface_c.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

namespace {

void set_err(char* error, size_t capacity, const char* message) {
    if (!error || capacity == 0) return;
    if (!message) { error[0] = '\0'; return; }
    const size_t n = std::min(std::strlen(message), capacity - 1);
    std::memcpy(error, message, n);
    error[n] = '\0';
}

struct ExampleState {
    const bamboo_native_host_api* host = nullptr;
    uint32_t width = 420;
    uint32_t height = 260;
    float scale = 1.0f;
    uint64_t frame_id = 0;
    float pointer_x = 0.5f;
    float pointer_y = 0.5f;
    uint32_t clicks = 0;

    std::vector<uint8_t> pixels{};
    bamboo_native_primitive primitives[4]{};
    std::string label{};
    std::vector<bamboo_native_point> wave{};
};

bamboo_native_result api_create(const bamboo_native_host_api* host,
                                const bamboo_native_surface_config* config,
                                void** out_instance, char* error,
                                size_t error_capacity) {
    if (!host || !config || !out_instance) {
        set_err(error, error_capacity, "example plugin: invalid arguments");
        return BAMBOO_NATIVE_ERROR_INVALID_ARGUMENT;
    }
    auto* st = new ExampleState();
    st->host = host;
    st->width = config->width;
    st->height = config->height;
    st->scale = config->scale;
    *out_instance = st;
    return BAMBOO_NATIVE_OK;
}

void api_destroy(void* instance) { delete static_cast<ExampleState*>(instance); }

bamboo_native_result api_resize(void* instance, uint32_t width, uint32_t height, float scale) {
    auto* st = static_cast<ExampleState*>(instance);
    if (!st) return BAMBOO_NATIVE_ERROR_INVALID_ARGUMENT;
    st->width = width;
    st->height = height;
    if (scale > 0.0f) st->scale = scale;
    return BAMBOO_NATIVE_OK;
}

bamboo_native_result api_noop_int(void*, int) { return BAMBOO_NATIVE_OK; }

bamboo_native_result api_paint(void* instance, const bamboo_native_frame_request* request,
                               bamboo_native_frame* out, char* error,
                               size_t error_capacity) {
    auto* st = static_cast<ExampleState*>(instance);
    if (!st || !request || !out) {
        set_err(error, error_capacity, "example plugin: invalid paint arguments");
        return BAMBOO_NATIVE_ERROR_INVALID_ARGUMENT;
    }
    st->frame_id++;
    out->struct_size = sizeof(*out);
    out->api_version = BAMBOO_NATIVE_ABI_VERSION;
    out->frame_id = st->frame_id;
    out->premultiplied = 1;
    const double t = request->time_seconds;
    const float pulse = float(0.5 + 0.5 * std::sin(t * 2.4));

    if (request->requested_mode == BAMBOO_NATIVE_MODE_PIXELS) {
        const uint32_t w = std::clamp(request->pixel_width, 1u, 512u);
        const uint32_t h = std::clamp(request->pixel_height, 1u, 512u);
        st->pixels.resize(size_t(w) * size_t(h) * 4u);
        for (uint32_t y = 0; y < h; ++y) {
            for (uint32_t x = 0; x < w; ++x) {
                uint8_t* p = st->pixels.data() + (size_t(y) * w + x) * 4u;
                const float fx = float(x) / float(std::max(1u, w - 1));
                const float fy = float(y) / float(std::max(1u, h - 1));
                p[0] = uint8_t(60 + 150 * fx);
                p[1] = uint8_t(40 + 120 * fy * pulse);
                p[2] = uint8_t(120 + 100 * (1.0f - fx));
                p[3] = 255;
            }
        }
        out->kind = BAMBOO_NATIVE_MODE_PIXELS;
        out->pixel_format = BAMBOO_NATIVE_PIXEL_RGBA8_UNORM;
        out->pixel_width = w;
        out->pixel_height = h;
        out->bytes_per_row = w * 4;
        out->pixels = st->pixels.data();
        return BAMBOO_NATIVE_OK;
    }

    const float w = float(st->width);
    const float h = float(st->height);
    st->label = "Native plugin frame " + std::to_string(st->frame_id) +
                "  clicks " + std::to_string(st->clicks);
    auto base = []() {
        bamboo_native_primitive p{};
        p.struct_size = sizeof(p);
        p.opacity = 1.0f;
        p.stroke_width = 2.0f;
        return p;
    };
    st->primitives[0] = base();
    st->primitives[0].kind = BAMBOO_NATIVE_PRIMITIVE_ROUND_RECT;
    st->primitives[0].has_fill = 1;
    st->primitives[0].fill = {0.08f, 0.10f, 0.14f, 1.0f};
    st->primitives[0].x = 0.0f; st->primitives[0].y = 0.0f;
    st->primitives[0].w = w; st->primitives[0].h = h;
    st->primitives[0].radius = 18.0f;

    st->primitives[1] = base();
    st->primitives[1].kind = BAMBOO_NATIVE_PRIMITIVE_ELLIPSE;
    st->primitives[1].has_fill = 1;
    st->primitives[1].fill = {0.35f + 0.4f * pulse, 0.55f, 0.95f, 1.0f};
    st->primitives[1].cx = st->pointer_x * w;
    st->primitives[1].cy = st->pointer_y * h;
    st->primitives[1].rx = 28.0f + 8.0f * pulse;
    st->primitives[1].ry = 28.0f + 8.0f * pulse;

    st->wave.clear();
    const int segments = 32;
    for (int i = 0; i <= segments; ++i) {
        const float fx = float(i) / float(segments);
        st->wave.push_back({fx * w, h * 0.72f + std::sin(fx * 12.0f + float(t) * 3.0f) * 18.0f});
    }
    st->primitives[2] = base();
    st->primitives[2].kind = BAMBOO_NATIVE_PRIMITIVE_POLYLINE;
    st->primitives[2].has_stroke = 1;
    st->primitives[2].stroke = {0.4f, 0.9f, 0.7f, 1.0f};
    st->primitives[2].stroke_width = 3.0f;
    st->primitives[2].points = st->wave.data();
    st->primitives[2].point_count = uint32_t(st->wave.size());
    st->primitives[2].closed = 0;

    st->primitives[3] = base();
    st->primitives[3].kind = BAMBOO_NATIVE_PRIMITIVE_TEXT;
    st->primitives[3].has_fill = 1;
    st->primitives[3].fill = {0.92f, 0.94f, 0.98f, 1.0f};
    st->primitives[3].text = st->label.c_str();
    st->primitives[3].text_length = uint32_t(st->label.size());
    st->primitives[3].x = 24.0f;
    st->primitives[3].y = 44.0f;
    st->primitives[3].font_size = 18.0f;
    st->primitives[3].bold = 1;

    out->kind = BAMBOO_NATIVE_MODE_PRIMITIVES;
    out->primitives = st->primitives;
    out->primitive_count = 4;
    return BAMBOO_NATIVE_OK;
}

void api_release_frame(void* instance, uint64_t) {
    (void)instance;
}

bamboo_native_result api_pointer_move(void* instance, const bamboo_native_pointer_event* e) {
    auto* st = static_cast<ExampleState*>(instance);
    if (!st || !e) return BAMBOO_NATIVE_ERROR_INVALID_ARGUMENT;
    if (st->width) st->pointer_x = e->x / float(st->width);
    if (st->height) st->pointer_y = e->y / float(st->height);
    return BAMBOO_NATIVE_OK;
}

bamboo_native_result api_pointer_button(void* instance, const bamboo_native_pointer_event* e) {
    auto* st = static_cast<ExampleState*>(instance);
    if (!st || !e) return BAMBOO_NATIVE_ERROR_INVALID_ARGUMENT;
    if (e->action == 1) st->clicks++;
    return BAMBOO_NATIVE_OK;
}

const bamboo_native_plugin_api kApi = {
    sizeof(bamboo_native_plugin_api), BAMBOO_NATIVE_ABI_VERSION,
    &api_create, &api_destroy, &api_resize, &api_noop_int, &api_noop_int,
    &api_paint, &api_release_frame, nullptr,
    &api_pointer_move, &api_pointer_button, nullptr, nullptr, nullptr, nullptr,
    nullptr, nullptr,
};

} // namespace

extern "C" BAMBOO_NATIVE_PLUGIN_EXPORT bamboo_native_result
bamboo_native_plugin_query(uint32_t host_abi_version, bamboo_native_plugin_metadata* out) {
    if (!out) return BAMBOO_NATIVE_ERROR_INVALID_ARGUMENT;
    if (host_abi_version != BAMBOO_NATIVE_ABI_VERSION) return BAMBOO_NATIVE_ERROR_ABI_MISMATCH;
    out->struct_size = sizeof(*out);
    out->api_version = BAMBOO_NATIVE_ABI_VERSION;
    out->id = "example_native_surface";
    out->name = "Native Surface Example";
    out->version = "0.1.0";
    out->description = "Animated primitives + pixels gradient example plugin";
    out->supported_modes = BAMBOO_NATIVE_MODE_PRIMITIVES | BAMBOO_NATIVE_MODE_PIXELS;
    out->flags = BAMBOO_NATIVE_PLUGIN_FLAG_PREMULTIPLIED | BAMBOO_NATIVE_PLUGIN_FLAG_ANIMATED;
    out->api = &kApi;
    return BAMBOO_NATIVE_OK;
}
