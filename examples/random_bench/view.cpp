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
    // Paint-only updates mutate the dynamic nodes in place each tick instead
    // of rebuilding the tree. BENCH_LEGACY_REBUILD=1 keeps the old build path
    // for A/B verification.
    bool paint_only = true;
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
        out.paint_only = !legacy || std::string(legacy) == "0";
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

void arm_tick(Ui& ui) {
    BenchState& s = state();
    if (!s.animate || s.armed) return;
    s.armed = true;
    ui.schedule_after(1.0f / 60.0f, [&ui]() {
        BenchState& st = state();
        st.armed = false;
        st.frame += 1;
        if (st.paint_only) {
            ui.request_paint();
            arm_tick(ui);
        } else {
            ui.request_repaint();
        }
    });
}

// Paint-only update: apply the frame counter, bars and two changing labels to
// the existing laid-out tree. No build, no layout, no snapshot churn.
void paint_update(Ui& ui) {
    BenchState& s = state();
    if (!s.paint_only) return;

    char frame_text[32];
    std::snprintf(frame_text, sizeof(frame_text), "FRAME %04llu",
                  static_cast<unsigned long long>(s.frame));
    const float frame_w = measure_text_width(frame_text, 12.0f, FontWeight::SemiBold);
    Element pill = ui.find("bench.frame_pill");
    Element pill_text = ui.find("bench.frame_pill_text");
    if (pill.valid() && pill_text.valid()) {
        Rect pr = pill.rect();
        const Rect tr = pill_text.rect();
        const float chrome = pr.w - tr.w;
        const float new_w = frame_w + chrome;
        const float right = pr.x + pr.w;
        const float dx = new_w - pr.w;
        pr.x = right - new_w;
        pr.w = new_w;
        pill.set_bounds(pr);
        Rect new_tr = tr;
        new_tr.x += dx;
        new_tr.w = frame_w;
        pill_text.set_bounds(new_tr).text_value(frame_text);
    }

    char live[32];
    std::snprintf(live, sizeof(live), "frame %04llu",
                  static_cast<unsigned long long>(s.frame));
    Element live_text = ui.find("bench.live_frame");
    if (live_text.valid()) {
        Rect lr = live_text.rect();
        lr.w = measure_text_width(live, 11.0f, FontWeight::Regular);
        live_text.set_bounds(lr).text_value(live);
    }

    Element bars = ui.find("bench.bars");
    if (bars.valid()) {
        const Rect br = bars.rect();
        for (int i = 0; i < kBars; ++i) {
            char key[32];
            std::snprintf(key, sizeof(key), "bench.bar.%d", i);
            Element bar = ui.find(key);
            if (!bar.valid()) continue;
            Rect r = bar.rect();
            const float h = 8.0f + float((uint64_t(i) * 17u + s.frame * 7u) % 37u);
            r.y = br.y + br.h - h;
            r.h = h;
            bar.set_bounds(r);
        }
    }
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
        bars.child(bar);
    }
    footer.child(bars);
    root.child(footer);

    if (s.paint_only) {
        ui.set_paint_update([&ui]() { paint_update(ui); });
    }
    return root;
}

} // namespace random_bench_example
