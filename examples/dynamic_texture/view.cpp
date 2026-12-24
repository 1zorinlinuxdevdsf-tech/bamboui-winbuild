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

#include "view.hpp"

#include <bamboo/components/dynamicimage/DynamicImageApi.hpp>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <memory>
#include <string>
#include <thread>
#include <vector>

using namespace bamboo;

namespace dynamic_texture_example {
namespace {

using dynamicimage::DynamicTexture;
using dynamicimage::PixelFormat;

std::shared_ptr<DynamicTexture> g_main;
std::shared_ptr<DynamicTexture> g_small;
std::atomic<bool> g_producer_started{false};
std::atomic<bool> g_timer_armed{false};
uint64_t g_seen_main = 0;
uint64_t g_seen_small = 0;

void draw_main_frame(uint32_t frame, std::vector<uint8_t>& rgba, int w, int h) {
    rgba.assign(size_t(w) * size_t(h) * 4u, 255);
    const float t = float(frame) / 60.0f;
    const int bx = int((0.5f + 0.38f * std::sin(t * 1.7f)) * float(w));
    const int by = int((0.5f + 0.38f * std::cos(t * 2.3f)) * float(h));
    for (int y = 0; y < h; ++y) {
        uint8_t* row = rgba.data() + size_t(y) * size_t(w) * 4u;
        for (int x = 0; x < w; ++x) {
            row[x * 4 + 0] = uint8_t((x * 180) / w);
            row[x * 4 + 1] = uint8_t((y * 160) / h);
            row[x * 4 + 2] = uint8_t(40 + ((x + y + int(frame) * 3) % 90));
            row[x * 4 + 3] = 255;
        }
    }
    // Bouncing ball with a soft edge.
    const int radius = h / 9;
    const int x0 = std::max(0, bx - radius), x1 = std::min(w, bx + radius);
    const int y0 = std::max(0, by - radius), y1 = std::min(h, by + radius);
    for (int y = y0; y < y1; ++y) {
        for (int x = x0; x < x1; ++x) {
            const float dx = float(x - bx) / float(radius);
            const float dy = float(y - by) / float(radius);
            if (dx * dx + dy * dy > 1.0f) continue;
            uint8_t* p = rgba.data() + (size_t(y) * size_t(w) + size_t(x)) * 4u;
            p[0] = 30; p[1] = 215; p[2] = 96; p[3] = 255;
        }
    }
    // Frame counter as block digits in the top-left corner.
    const char* digits = "0123456789";
    (void)digits;
    const int blocks = int((frame % 60) / 6);
    for (int i = 0; i < 10; ++i) {
        const bool on = i < blocks + 1;
        const int x = 16 + i * 18, y = 16;
        for (int yy = y; yy < y + 22; ++yy) {
            uint8_t* row = rgba.data() + size_t(yy) * size_t(w) * 4u;
            for (int xx = x; xx < x + 12 && xx < w; ++xx) {
                if (xx < 0) continue;
                row[xx * 4 + 0] = on ? 255 : 70;
                row[xx * 4 + 1] = on ? 255 : 80;
                row[xx * 4 + 2] = on ? 255 : 90;
                row[xx * 4 + 3] = 255;
            }
        }
    }
}

void draw_small_frame(uint32_t frame, std::vector<uint8_t>& bgra, int w, int h) {
    bgra.assign(size_t(w) * size_t(h) * 4u, 255);
    const int cell = 16;
    const int shift = int(frame / 4) % (cell * 2);
    for (int y = 0; y < h; ++y) {
        uint8_t* row = bgra.data() + size_t(y) * size_t(w) * 4u;
        for (int x = 0; x < w; ++x) {
            const bool light = (((x + shift) / cell) + (y / cell)) % 2 == 0;
            // Stored as BGRA on purpose: update() must swap red and blue.
            row[x * 4 + 0] = light ? 40 : 18;
            row[x * 4 + 1] = light ? 200 : 24;
            row[x * 4 + 2] = light ? 96 : 32;
            row[x * 4 + 3] = 255;
        }
    }
}

void producer() {
    std::vector<uint8_t> main_rgba;
    std::vector<uint8_t> small_bgra;
    uint32_t frame = 0;
    auto next = std::chrono::steady_clock::now();
    while (true) {
        next += std::chrono::milliseconds(16);
        draw_main_frame(frame, main_rgba, 640, 360);
        g_main->update_rgba(std::make_shared<const std::vector<uint8_t>>(main_rgba), 640, 360);
        draw_small_frame(frame, small_bgra, 320, 180);
        g_small->update(small_bgra.data(), 320, 180, 0, PixelFormat::BGRA8);
        ++frame;
        std::this_thread::sleep_until(next);
        if (std::chrono::steady_clock::now() > next + std::chrono::milliseconds(100)) {
            next = std::chrono::steady_clock::now();
        }
    }
}

void arm_timer(Ui& ui) {
    if (g_timer_armed.exchange(true)) return;
    ui.schedule_after(1.0f / 60.0f, [&ui]() {
        g_timer_armed.store(false);
        const uint64_t gm = g_main ? g_main->generation() : 0;
        const uint64_t gs = g_small ? g_small->generation() : 0;
        if (gm != g_seen_main || gs != g_seen_small) {
            g_seen_main = gm;
            g_seen_small = gs;
            ui.request_repaint();
        }
        arm_timer(ui);
    });
}

Element label(const std::string& value, float size, Color color, FontWeight weight = FontWeight::Regular) {
    Element node = text(value);
    node.text_size(size).text_color(color).font_weight(weight).text_selectable(false);
    return node;
}

} // namespace

Element build(Ui& ui) {
    if (!g_producer_started.exchange(true)) {
        g_main = std::make_shared<DynamicTexture>();
        g_small = std::make_shared<DynamicTexture>();
        std::thread(producer).detach();
    }
    arm_timer(ui);

    Element root = div().flex_col().size_full().bg(rgb(0x121212)).p(20.0f).gap(12.0f);
    root.child(label("DynamicTexture producer @ 60 fps", 18.0f, rgb(0xFFFFFF), FontWeight::Bold));
    root.child(label("generation main=" + std::to_string(g_main->generation()) +
                         " small=" + std::to_string(g_small->generation()) +
                         " (small texture fed as BGRA8)",
                     12.0f, rgb(0xB3B3B3)));

    dynamicimage::DynamicImageProps main_props;
    main_props.texture = g_main;
    main_props.width = 860.0f;
    main_props.height = 484.0f;
    main_props.fit = dynamicimage::Fit::Contain;
    main_props.radius = 12.0f;
    main_props.background = "#000000";
    root.child(dynamicimage::build(main_props));

    dynamicimage::DynamicImageProps small_props;
    small_props.texture = g_small;
    small_props.width = 430.0f;
    small_props.height = 242.0f;
    small_props.fit = dynamicimage::Fit::Cover;
    small_props.radius = 12.0f;
    small_props.background = "#000000";
    root.child(dynamicimage::build(small_props));
    return root;
}

} // namespace dynamic_texture_example
