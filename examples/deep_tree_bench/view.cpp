#include "view.hpp"

#include <array>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <string>

using namespace bamboo;

namespace deep_tree_bench_example {
namespace {

constexpr int kDepth = 12;
constexpr int kSplitLevels = 5;
constexpr int kLeaves = 1 << kSplitLevels;
constexpr uint32_t kPalette[8] = {
    0x60A5FA, 0xF472B6, 0x34D399, 0xFBBF24,
    0xA78BFA, 0xFB7185, 0x22D3EE, 0xFB923C,
};

const Color kBg = rgb(0x0B1018);
const Color kSurface = rgb(0x111A24);
const Color kSurfaceAlt = rgb(0x1C2836);
const Color kBorder = rgb(0x1E2C3B);
const Color kFg = rgb(0xE8F1FA);
const Color kTitle = rgb(0xF1F5F9);
const Color kSubtitle = rgb(0x7C8CA0);
const Color kPillBg = rgb(0x121B26);
const Color kPillBorder = rgb(0x243446);
const Color kPillFg = rgb(0x9FB3C8);

struct LeafData {
    uint32_t value = 0;
    uint32_t progress = 0;
    uint32_t accent = 0;
};

struct BenchState {
    std::array<LeafData, kLeaves> leaves{};
    uint64_t frame = 0;
    bool armed = false;
    bool animate = true;
    // Paint-only experiment: static layout + in-place updates of bars, active
    // leaf texts and the frame pill. Default (false) keeps the v3 dynamic
    // layout rebuild path.
    bool paint_only = false;
    bool static_layout = false;
    bool log_fps = false;
    uint64_t fps_frames = 0;
    std::chrono::steady_clock::time_point fps_start{};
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
        for (LeafData& leaf : out.leaves) {
            leaf.value = next_rand(seed) % 1000;
            leaf.progress = next_rand(seed) % 101;
            leaf.accent = next_rand(seed) % 8;
        }
        const char* anim = std::getenv("BENCH_ANIM");
        out.animate = !anim || std::string(anim) != "0";
        const char* po = std::getenv("BENCH_PAINT_ONLY");
        out.paint_only = po && std::string(po) != "0";
        const char* sl = std::getenv("BENCH_STATIC_LAYOUT");
        out.static_layout = out.paint_only || (sl && std::string(sl) != "0");
        const char* fps = std::getenv("BENCH_FPS");
        out.log_fps = fps && std::string(fps) != "0";
        out.fps_start = std::chrono::steady_clock::now();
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

void advance_leaves(BenchState& s) {
    const size_t active = size_t(s.frame % 8u);
    for (size_t i = 0; i < s.leaves.size(); ++i) {
        if (i % 8 == active) {
            LeafData& leaf = s.leaves[i];
            leaf.value = (leaf.value + uint32_t(1 + i % 7)) % 1000u;
        }
    }
}

void arm_tick(Ui& ui) {
    BenchState& s = state();
    if (!s.animate || s.armed) return;
    s.armed = true;
    ui.schedule_after(1.0f / 60.0f, [&ui]() {
        BenchState& st = state();
        st.armed = false;
        st.frame += 1;
        advance_leaves(st);
        if (st.paint_only) {
            ui.request_paint();
            arm_tick(ui);
        } else {
            // Normal path: request a full rebuild + layout on the next frame.
            ui.request_repaint();
        }
    });
}

Element make_leaf(int index, uint64_t frame) {
    BenchState& s = state();
    char key_buf[48];
    const LeafData& data = s.leaves[size_t(index)];
    const uint32_t value = data.value;
    const uint32_t progress =
        uint32_t((uint64_t(data.progress) + frame * uint64_t(1 + index % 5)) % 101u);
    const Color accent = rgb(kPalette[data.accent % 8]);

    char text_buf[24];
    std::snprintf(text_buf, sizeof(text_buf), "L%03d %03u", index, value);

    Element card = div().flex_col().gap(1.0f).p(1.0f).rounded(4.0f)
                       .bg(kSurface).border(1.0f, accent);
    Element leaf_text = label(text_buf, 8.5f, kFg, FontWeight::Bold);
    std::snprintf(key_buf, sizeof(key_buf), "deep.leaf_text.%d", index);
    leaf_text.key(key_buf);
    card.child(leaf_text);

    Element track = div().w(pct(100.0f)).h(px(3.0f)).bg(kSurfaceAlt);
    std::snprintf(key_buf, sizeof(key_buf), "deep.track.%d", index);
    track.key(key_buf);
    Element fill = div().h(pct(100.0f)).w(pct(float(progress))).bg(accent);
    std::snprintf(key_buf, sizeof(key_buf), "deep.fill.%d", index);
    fill.key(key_buf);
    track.child(fill);
    card.child(track);
    return card;
}

Element make_node(int depth, int& leaf_index, uint64_t frame, float grow_weight) {
    if (depth == kDepth) {
        const int index = leaf_index++;
        Element leaf = make_leaf(index, frame);
        leaf.grow(grow_weight).basis(px(0.0f));
        return leaf;
    }

    const uint64_t lf = state().static_layout ? 0u : frame;
    const float gap = 2.0f + float((lf + uint64_t(depth)) % 3u);
    const bool horizontal = (depth % 2) == 0;

    Element node = div().p(1.0f).gap(gap);
    if (depth % 6 == 0) {
        node.rounded(4.0f).border(1.0f, kBorder);
    }
    if (horizontal) {
        node.flex_row();
    } else {
        node.flex_col();
    }

    if (depth < kSplitLevels) {
        const float w0 = float(5 + ((lf + uint64_t(depth)) % 2u));
        const float w1 = float(5 + ((lf + uint64_t(depth) + 1u) % 2u));
        node.child(make_node(depth + 1, leaf_index, frame, w0));
        node.child(make_node(depth + 1, leaf_index, frame, w1));
    } else {
        node.child(make_node(depth + 1, leaf_index, frame, 1.0f));
    }
    node.grow(grow_weight).basis(px(0.0f));
    return node;
}

// Paint-only update for the static-layout mode: each tick changes 32 bar
// widths, 4 active leaf labels and the header frame pill without rebuilding
// or re-laying out the 383-node tree.
void paint_update(Ui& ui) {
    BenchState& s = state();
    if (!s.paint_only) return;

    char frame_text[32];
    std::snprintf(frame_text, sizeof(frame_text), "FRAME %04llu",
                  static_cast<unsigned long long>(s.frame));
    const float frame_w =
        measure_text_width(frame_text, 11.0f, FontWeight::SemiBold);
    Element pill = ui.find("deep.frame_pill");
    Element pill_label = ui.find("deep.frame_pill_text");
    if (pill.valid() && pill_label.valid()) {
        Rect pr = pill.rect();
        const Rect tr = pill_label.rect();
        const float chrome = pr.w - tr.w;
        const float new_w = frame_w + chrome;
        const float right = pr.x + pr.w;
        const float dx = new_w - pr.w;
        pr.x = right - new_w;
        pr.w = new_w;
        pill.set_bounds(pr);
        Rect nr = tr;
        nr.x += dx;
        nr.w = frame_w;
        pill_label.set_bounds(nr).text_value(frame_text);
    }

    for (int i = 0; i < kLeaves; ++i) {
        const LeafData& data = s.leaves[size_t(i)];
        char key[48];
        std::snprintf(key, sizeof(key), "deep.track.%d", i);
        Element track = ui.find(key);
        std::snprintf(key, sizeof(key), "deep.fill.%d", i);
        Element fill = ui.find(key);
        if (track.valid() && fill.valid()) {
            const uint32_t progress =
                uint32_t((uint64_t(data.progress) +
                          s.frame * uint64_t(1 + i % 5)) % 101u);
            const Rect tr = track.rect();
            Rect fr = fill.rect();
            fr.x = tr.x;
            fr.y = tr.y;
            fr.w = tr.w * (float(progress) / 100.0f);
            fr.h = tr.h;
            fill.set_bounds(fr).w(pct(float(progress)));
        }
        if ((i % 8) == int(s.frame % 8u)) {
            char text[24];
            std::snprintf(text, sizeof(text), "L%03d %03u", i, data.value);
            std::snprintf(key, sizeof(key), "deep.leaf_text.%d", i);
            Element leaf_text = ui.find(key);
            if (leaf_text.valid()) {
                Rect lr = leaf_text.rect();
                lr.w = measure_text_width(text, 8.5f, FontWeight::Bold);
                leaf_text.set_bounds(lr).text_value(text);
            }
        }
    }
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

    if (s.log_fps) {
        s.fps_frames += 1;
        const auto now = std::chrono::steady_clock::now();
        const auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(
                            now - s.fps_start)
                            .count();
        if (ms >= 1000) {
            std::printf("BENCH_FPS %.1f\n",
                        double(s.fps_frames) * 1000.0 / double(ms));
            std::fflush(stdout);
            s.fps_frames = 0;
            s.fps_start = now;
        }
    }

    Element root = div().flex_col().size_full().p(16.0f).gap(10.0f).bg(kBg);

    Element header = div().flex().items_center().justify_between()
                         .h(px(38.0f)).w(pct(100.0f));
    Element title_col = div().flex_col().gap(1.0f);
    title_col.child(label("Deep Tree Benchmark", 20.0f, kTitle, FontWeight::Bold));
    title_col.child(label("seed 0x5EED1234 · depth 12 · 383 nodes · 32 leaves",
                          10.0f, kSubtitle));
    header.child(title_col);

    char frame_text[32];
    std::snprintf(frame_text, sizeof(frame_text), "FRAME %04llu",
                  static_cast<unsigned long long>(s.frame));
    Element pill = div().flex().items_center().h(px(26.0f)).px(10.0f)
                       .rounded(8.0f).bg(kPillBg).border(1.0f, kPillBorder)
                       .key("deep.frame_pill");
    Element frame_label = label(frame_text, 11.0f, kPillFg, FontWeight::SemiBold);
    frame_label.key("deep.frame_pill_text");
    pill.child(frame_label);
    header.child(pill);
    root.child(header);

    int leaf_index = 0;
    root.child(make_node(0, leaf_index, s.frame, 1.0f));

    if (s.paint_only) {
        ui.set_paint_update([&ui]() { paint_update(ui); });
    }
    return root;
}

} // namespace deep_tree_bench_example
