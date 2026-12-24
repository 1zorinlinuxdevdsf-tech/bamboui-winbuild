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

// CSS layout-animation microbenchmark: steady-state cost and heap allocations
// of sampling a layout channel + incremental subtree relayout, compared with a
// full layout pass and the no-op relayout path. Overrides global new/delete to
// count allocations inside the loop.

#include <bamboo/anim/AnimClip.hpp>
#include <bamboo/anim/CssEffect.hpp>
#include <bamboo/anim/CssLayout.hpp>
#include <bamboo/anim/CssProperties.hpp>
#include <bamboo/bamboo.hpp>
#include <bamboo/core/frame.hpp>
#include <bamboo/ui/layout.hpp>

#include "layout/layout.hpp"

#include <atomic>

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <new>
#include <span>
#include <string>
#if defined(_WIN32)
#include <malloc.h>
#endif

namespace {

void* aligned_alloc_bytes(std::size_t size, std::size_t align) {
#if defined(_WIN32)
    return _aligned_malloc(size, align);
#else
    void* p = nullptr;
    if (posix_memalign(&p, align, size) != 0) return nullptr;
    return p;
#endif
}

void aligned_free_bytes(void* p) {
#if defined(_WIN32)
    _aligned_free(p);
#else
    std::free(p);
#endif
}
std::atomic<bool> g_count{false};
std::atomic<uint64_t> g_allocs{0};
std::atomic<uint64_t> g_bytes{0};
void note_alloc(std::size_t n) {
    if (!g_count.load(std::memory_order_relaxed)) return;
    g_allocs.fetch_add(1, std::memory_order_relaxed);
    g_bytes.fetch_add(n, std::memory_order_relaxed);
}
} // namespace

void* operator new(std::size_t n) {
    note_alloc(n);
    void* p = std::malloc(n == 0 ? 1 : n);
    if (!p) throw std::bad_alloc();
    return p;
}
void* operator new[](std::size_t n) { return ::operator new(n); }
void* operator new(std::size_t n, const std::nothrow_t&) noexcept {
    note_alloc(n);
    return std::malloc(n == 0 ? 1 : n);
}
void* operator new[](std::size_t n, const std::nothrow_t&) noexcept {
    return ::operator new(n, std::nothrow);
}
void operator delete(void* p) noexcept { std::free(p); }
void operator delete[](void* p) noexcept { std::free(p); }
void operator delete(void* p, std::size_t) noexcept { std::free(p); }
void operator delete[](void* p, std::size_t) noexcept { std::free(p); }
void* operator new(std::size_t n, std::align_val_t a) {
    note_alloc(n);
    const std::size_t align = static_cast<std::size_t>(a);
    void* p = aligned_alloc_bytes(n == 0 ? 1 : n,
                                  align < sizeof(void*) ? sizeof(void*) : align);
    if (!p) throw std::bad_alloc();
    return p;
}
void operator delete(void* p, std::align_val_t) noexcept { aligned_free_bytes(p); }
void operator delete(void* p, std::size_t, std::align_val_t) noexcept { aligned_free_bytes(p); }

using namespace bamboo;

int main(int argc, char** argv) {
    int iterations = 200;
    if (argc > 1) {
        iterations = std::atoi(argv[1]);
        if (iterations < 1) iterations = 1;
    }
    Frame frame;
    frame.begin(400.0f, 300.0f, 1);
    detail::set_frame(&frame);
    Element root = div().flex_row().w(px(400.0f)).h(px(300.0f)).gap(8.0f).p(8.0f);
    Element panel = div().flex_row().w(px(260.0f)).h(px(120.0f)).gap(6.0f);
    Element a = div().w(px(40.0f)).h(px(40.0f));
    Element b = div().w(px(40.0f)).h(px(40.0f));
    panel.child(a).child(b);
    root.child(panel);
    frame.append(frame.root(), root.id());
    detail::set_frame(nullptr);
    const NodeId root_id = frame.root();
    const NodeId aid = a.id();
    layout::compute(frame, root_id, 400.0f, 300.0f, 1.0f);

    const char* json = R"json({
      "schema": 2, "id": "test/bench/width", "scope": "test", "target": "*",
      "role": "css", "trigger": "manual", "description": "bench",
      "keyframes": { "from": { "width": "40px" }, "to": { "width": "180px" } },
      "animation": { "duration_ms": 1000, "timing_function": "linear", "fill_mode": "both" }
    })json";
    std::string error;
    auto clip = anim::parse_clip(json, &error);
    if (!clip || !clip->css) {
        std::printf("bench parse error: %s\n", error.c_str());
        return 1;
    }
    const auto* data = clip->css.get();
    Node& node = frame.node(aid);
    node.css_layout_base = anim::capture_css_layout_base(node);

    auto one_pass = [&](double local_ms) {
        Style base = node.style;
        anim::restore_css_layout_base(base, node.css_layout_base);
        anim::CssLayer layer;
        layer.animation = data;
        layer.local_time_ms = local_ms;
        anim::CssLengthContext ctx = anim::css_length_context_for_node(frame, aid);
        ctx.auto_w = node.css_layout_base.auto_w;
        ctx.auto_h = node.css_layout_base.auto_h;
        const anim::CssLayoutSampleResult res = anim::sample_css_layout_layers(
            std::span<const anim::CssLayer>(&layer, 1), base, ctx, ctx.reference_w,
            ctx.reference_h);
        anim::copy_css_layout_properties(node.style, res.style);
        node.layout_dirty = true;
        layout::relayout_dirty(frame, root_id, 1.0f);
    };

    for (int i = 0; i < 8; ++i) one_pass(double(i) * 100.0);

    g_allocs.store(0, std::memory_order_relaxed);
    g_bytes.store(0, std::memory_order_relaxed);
    g_count.store(true, std::memory_order_relaxed);
    const auto t0 = std::chrono::steady_clock::now();
    for (int i = 0; i < iterations; ++i) one_pass(1000.0 * double(i % 11) / 10.0);
    const auto t1 = std::chrono::steady_clock::now();
    g_count.store(false, std::memory_order_relaxed);
    const uint64_t anim_allocs = g_allocs.load(std::memory_order_relaxed);
    const uint64_t anim_bytes = g_bytes.load(std::memory_order_relaxed);
    const double anim_ms = std::chrono::duration<double, std::milli>(t1 - t0).count();

    const auto f0 = std::chrono::steady_clock::now();
    for (int i = 0; i < iterations; ++i)
        layout::compute(frame, root_id, 400.0f, 300.0f, 1.0f);
    const auto f1 = std::chrono::steady_clock::now();
    const double full_ms = std::chrono::duration<double, std::milli>(f1 - f0).count();

    frame.node(aid).css_layout_base.valid = false;
    const auto n0 = std::chrono::steady_clock::now();
    for (int i = 0; i < iterations; ++i) {
        (void)layout::relayout_dirty(frame, root_id, 1.0f);
    }
    const auto n1 = std::chrono::steady_clock::now();
    const double noop_ms = std::chrono::duration<double, std::milli>(n1 - n0).count();

    std::printf(
        "layout_anim_bench nodes=%u iterations=%d anim_ms_per_pass=%.4f "
        "allocs_per_pass=%.2f bytes_per_pass=%.1f full_layout_ms_per_pass=%.4f "
        "noop_relayout_ms_per_pass=%.5f\n",
        unsigned(frame.node_count()), iterations, anim_ms / double(iterations),
        double(anim_allocs) / double(iterations), double(anim_bytes) / double(iterations),
        full_ms / double(iterations), noop_ms / double(iterations));
    return 0;
}
