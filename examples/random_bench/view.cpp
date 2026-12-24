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

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

using namespace bamboo;

namespace random_bench_example {
namespace {

constexpr int kCards = 25;
constexpr int kBars = 32;
constexpr uint32_t kPalette[8] = {
    0x60A5FA, 0xF472B6, 0x34D399, 0xFBBF24,
    0xA78BFA, 0xFB7185, 0x22D3EE, 0xFB923C,
};

struct CardData {
    uint32_t value = 0;
    uint32_t progress = 0;
    uint32_t accent = 0;
    uint32_t code = 0;
};

struct BenchState {
    std::array<CardData, kCards> cards{};
    uint64_t frame = 0;
    bool armed = false;
    bool animate = true;
    // Default path: bindings update the retained tree in place when the tick
    // Signal changes (no rebuild, no layout). BENCH_LEGACY_REBUILD=1 keeps the
    // build-per-tick path for A/B verification.
    bool legacy_rebuild = false;
    Signal<uint64_t> tick{0};
};

std::chrono::steady_clock::time_point g_start{};
bool g_printed = false;

uint32_t next_rand(uint32_t& state) {
    state ^= state << 13;
    state ^= state >> 17;
    state ^= state << 5;
    return state;
}

BenchState& state() {
    static BenchState s = [] {
        BenchState out;
        uint32_t seed = 0x5EED1234u;
        for (CardData& card : out.cards) {
            card.value = next_rand(seed) % 1000;
            card.progress = next_rand(seed) % 101;
            card.accent = next_rand(seed) % 8;
            card.code = next_rand(seed) % 9000 + 1000;
        }
        const char* anim = std::getenv("BENCH_ANIM");
        out.animate = !anim || std::string(anim) != "0";
        const char* legacy = std::getenv("BENCH_LEGACY_REBUILD");
        out.legacy_rebuild = legacy && std::string(legacy) != "0";
        return out;
    }();
    return s;
}

Element label(const std::string& value, float size, Color color,
              FontWeight weight = FontWeight::Regular) {
    Element node = text(value);
    node.text_size(size).text_color(color).font_weight(weight).text_selectable(false);
    return node;
}

std::string format_frame_text(uint64_t frame) {
    char buf[32];
    std::snprintf(buf, sizeof(buf), "FRAME %04llu",
                  static_cast<unsigned long long>(frame));
    return buf;
}

std::string format_live_text(uint64_t frame) {
    char buf[32];
    std::snprintf(buf, sizeof(buf), "frame %04llu",
                  static_cast<unsigned long long>(frame));
    return buf;
}

void arm_tick(Ui& ui) {
    BenchState& s = state();
    if (!s.animate || s.armed) return;
    s.armed = true;
    ui.schedule_after(1.0f / 60.0f, [&ui]() {
        BenchState& st = state();
        st.armed = false;
        st.frame += 1;
        if (st.legacy_rebuild) {
            ui.request_repaint();
        } else {
            // One shared Signal drives every live binding of this scene; the
            // host updates only the bound nodes and repaints their damage.
            st.tick.set(st.frame);
            arm_tick(ui);
        }
    });
}

Element make_card(int index, const CardData& data) {
    const Color accent = rgb(kPalette[data.accent % 8]);
    Element card = div().flex_col().justify_between()
                       .grow(1.0f).basis(px(0.0f)).h(px(100.0f))
                       .p(12.0f).rounded(12.0f).bg(rgb(0x111A24))
                       .border(1.0f, rgb(0x1E2C3B));

    char title[32];
    std::snprintf(title, sizeof(title), "Item %02d", index + 1);
    Element top = div().flex().items_center().justify_between();
    top.child(label(title, 11.0f, rgb(0x8FA3B8), FontWeight::Medium));
    top.child(div().size(px(8.0f), px(8.0f)).rounded_full().bg(accent));
    card.child(top);

    char value[16];
    std::snprintf(value, sizeof(value), "%03u", data.value);
    card.child(label(value, 24.0f, rgb(0xE8F1FA), FontWeight::Bold));

    char progress[16];
    std::snprintf(progress, sizeof(progress), "%03u%%", data.progress);
    Element track = div().flex().items_center().grow(1.0f).basis(px(0.0f))
                        .h(px(5.0f)).rounded_full().bg(rgb(0x1C2836)).clip();
    track.child(div().h(px(5.0f)).w(pct(float(data.progress)))
                    .rounded_full().bg(accent));
    Element bottom = div().flex().items_center().gap(8.0f).w(pct(100.0f));
    bottom.child(track);
    bottom.child(label(progress, 10.0f, rgb(0x8FA3B8)));
    card.child(bottom);
    return card;
}

} // namespace

void mark_start(std::chrono::steady_clock::time_point start) {
    g_start = start;
}

Element build(Ui& ui) {
    if (!g_printed) {
        g_printed = true;
        const auto us = std::chrono::duration_cast<std::chrono::microseconds>(
                            std::chrono::steady_clock::now() - g_start)
                            .count();
        std::printf("FIRST_RENDER_US %lld\n", static_cast<long long>(us));
        std::fflush(stdout);
    }

    BenchState& s = state();
    arm_tick(ui);

    Element root = div().flex_col().size_full().p(24.0f).gap(14.0f)
                       .bg(rgb(0x0B1018));

    Element header = div().flex().items_center().justify_between()
                         .h(px(46.0f)).w(pct(100.0f));
    Element title_col = div().flex_col().gap(2.0f);
    title_col.child(label("Random UI Benchmark", 24.0f, rgb(0xF1F5F9),
                          FontWeight::Bold));
    title_col.child(label("seed 0x5EED1234 · 25 cards · 32 bars", 11.0f,
                          rgb(0x7C8CA0)));
    header.child(title_col);

    char frame_text[32];
    std::snprintf(frame_text, sizeof(frame_text), "FRAME %04llu",
                  static_cast<unsigned long long>(s.frame));
    Element frame_pill = div().flex().items_center().h(px(30.0f)).px(12.0f)
                             .rounded(9.0f).bg(rgb(0x121B26))
                             .border(1.0f, rgb(0x243446))
                             .key("bench.frame_pill");
    Element frame_label = label(frame_text, 12.0f, rgb(0x9FB3C8),
                                FontWeight::SemiBold);
    frame_label.key("bench.frame_pill_text");
    frame_pill.child(frame_label);
    {
        BenchState* sp = &s;
        const Signal<uint64_t>* tick = &s.tick;
        const float pill_chrome = frame_pill.style().padding.left +
                                  frame_pill.style().padding.right +
                                  frame_pill.style().border_width * 2.0f;
        const float label_pad = frame_pill.style().padding.left +
                                frame_pill.style().border_width;
        frame_label.bind_text([sp]() { return format_frame_text(sp->frame); }, {tick});
        frame_label.bind_bounds(
            [sp, label_pad](const Rect& rect, const Rect& parent) {
                const float tw = measure_text_width(format_frame_text(sp->frame), 12.0f,
                                                    FontWeight::SemiBold);
                Rect out = rect;
                out.x = parent.x + label_pad;
                out.w = tw;
                return out;
            },
            {tick});
        frame_pill.bind_bounds(
            [sp, pill_chrome](const Rect& rect, const Rect& parent) {
                const float tw = measure_text_width(format_frame_text(sp->frame), 12.0f,
                                                    FontWeight::SemiBold);
                const float new_w = tw + pill_chrome;
                Rect out = rect;
                out.x = parent.x + parent.w - new_w;
                out.w = new_w;
                return out;
            },
            {tick});
    }
    header.child(frame_pill);
    root.child(header);

    Element grid = div().flex_col().gap(12.0f).w(pct(100.0f));
    for (int row = 0; row < 5; ++row) {
        Element row_el = div().flex().gap(12.0f).w(pct(100.0f));
        for (int col = 0; col < 5; ++col) {
            const int index = row * 5 + col;
            row_el.child(make_card(index, s.cards[size_t(index)]));
        }
        grid.child(row_el);
    }
    root.child(grid);

    Element footer = div().flex().items_center().gap(14.0f).h(px(78.0f))
                         .p(14.0f).rounded(14.0f).bg(rgb(0x111A24))
                         .border(1.0f, rgb(0x1E2C3B));
    Element left = div().flex_col().gap(2.0f).w(px(118.0f));
    left.child(label("LIVE SIGNAL", 9.5f, rgb(0x8FA3B8), FontWeight::SemiBold));
    char live[32];
    std::snprintf(live, sizeof(live), "frame %04llu",
                  static_cast<unsigned long long>(s.frame));
    Element live_label = label(live, 11.0f, rgb(0xD7E3EF));
    live_label.key("bench.live_frame");
    {
        BenchState* sp = &s;
        const Signal<uint64_t>* tick = &s.tick;
        live_label.bind_text([sp]() { return format_live_text(sp->frame); }, {tick});
        live_label.bind_bounds(
            [sp](const Rect& rect, const Rect&) {
                Rect out = rect;
                out.w = measure_text_width(format_live_text(sp->frame), 11.0f,
                                           FontWeight::Regular);
                return out;
            },
            {tick});
    }
    left.child(live_label);
    footer.child(left);

    Element bars = div().flex().items_end().gap(3.0f).grow(1.0f).basis(px(0.0f))
                       .h(px(46.0f)).clip().key("bench.bars");
    for (int i = 0; i < kBars; ++i) {
        const int h = 8 + int((uint64_t(i) * 17u + s.frame * 7u) % 37u);
        char bar_key[32];
        std::snprintf(bar_key, sizeof(bar_key), "bench.bar.%d", i);
        Element bar = div().grow(1.0f).basis(px(0.0f)).h(px(float(h)))
                           .rounded(3.0f).bg(rgb(kPalette[size_t(i) % 8]));
        bar.key(bar_key);
        {
            BenchState* sp = &s;
            const Signal<uint64_t>* tick = &s.tick;
            bar.bind_bounds(
                [sp, tick, i](const Rect& rect, const Rect& parent) {
                    (void)tick;
                    const float bh = 8.0f +
                        float((uint64_t(i) * 17u + sp->frame * 7u) % 37u);
                    Rect out = rect;
                    out.y = parent.y + parent.h - bh;
                    out.h = bh;
                    return out;
                },
                {tick});
        }
        bars.child(bar);
    }
    footer.child(bars);
    root.child(footer);

    return root;
}

} // namespace random_bench_example
