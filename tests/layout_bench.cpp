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

// Reproducible layout microbenchmark (P2.1).
//
// Builds a deterministic container-only tree (rows, columns, wrap and grid,
// no text so the measurement is the layout engine itself), runs full
// layout::compute() passes while varying the available width, and reports
// heap allocations per pass, bytes and wall time. Overrides global new/delete
// so allocations done by std::vector inside the layout pass are counted.
//
// Usage: bamboo_layout_bench [iterations]

#include <bamboo/bamboo.hpp>
#include <bamboo/core/frame.hpp>

#include "layout/layout.hpp"

#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <new>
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

namespace {

Element make_branch(int depth, int& serial) {
    const int id = serial++;
    Element node = div();
    if (depth % 2 == 0) node.flex_row();
    else node.flex_col();
    node.gap(2.0f + float(id % 3)).p(1.0f);
    if (depth == 0) {
        node.grow(1.0f).basis(px(0.0f));
        return node;
    }
    if (depth > 1) {
        node.child(make_branch(depth - 1, serial));
        node.child(make_branch(depth - 1, serial));
    } else {
        node.w(px(18.0f + float(id % 5) * 3.0f))
            .h(px(10.0f + float(id % 4) * 2.0f))
            .grow(float(id % 2))
            .basis(px(0.0f));
    }
    return node;
}

Element build_scene() {
    Element root = div().flex().gap(6.0f).p(8.0f);
    int serial = 0;
    root.child(make_branch(7, serial));

    Element wrap = div().wrap().w(px(180.0f)).h(px(120.0f)).gap(4.0f).p(2.0f);
    for (int i = 0; i < 24; ++i) {
        wrap.child(div().w(px(28.0f + float(i % 4) * 6.0f)).h(px(16.0f)));
    }
    root.child(wrap);

    Element grid = div().grid().grid_auto_fill(48.0f).w(px(220.0f)).gap(4.0f);
    for (int i = 0; i < 36; ++i) {
        grid.child(div().h(px(18.0f)).w(px(30.0f + float(i % 3) * 4.0f)));
    }
    root.child(grid);
    return root;
}

} // namespace

int main(int argc, char** argv) {
    int iterations = 200;
    if (argc > 1) {
        iterations = std::atoi(argv[1]);
        if (iterations < 1) iterations = 1;
    }

    Frame frame;
    frame.begin(960.0f, 720.0f, 1);
    detail::set_frame(&frame);
    Element root = build_scene();
    const NodeId root_id = root.id();
    frame.append(frame.root(), root_id);
    detail::set_frame(nullptr);

    for (int i = 0; i < 3; ++i) {
        layout::compute(frame, frame.root(), 960.0f + float(i * 37), 720.0f, 1.0f);
    }

    g_allocs.store(0, std::memory_order_relaxed);
    g_bytes.store(0, std::memory_order_relaxed);
    g_count.store(true, std::memory_order_relaxed);
    const auto start = std::chrono::steady_clock::now();
    for (int i = 0; i < iterations; ++i) {
        const float width = 960.0f + float(i % 7) * 37.0f;
        layout::compute(frame, frame.root(), width, 720.0f, 1.0f);
    }
    const auto end = std::chrono::steady_clock::now();
    g_count.store(false, std::memory_order_relaxed);

    const uint64_t allocs = g_allocs.load(std::memory_order_relaxed);
    const uint64_t bytes = g_bytes.load(std::memory_order_relaxed);
    const double ms = std::chrono::duration<double, std::milli>(end - start).count();
    const double per_pass = double(allocs) / double(iterations);
    const double bytes_pass = double(bytes) / double(iterations);
    const double ms_pass = ms / double(iterations);

    std::printf("layout_bench nodes=%u iterations=%d allocs_per_pass=%.1f bytes_per_pass=%.0f ms_per_pass=%.4f total_ms=%.2f\n",
                unsigned(frame.node_count()), iterations, per_pass, bytes_pass, ms_pass, ms);
    return 0;
}
