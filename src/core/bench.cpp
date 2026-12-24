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

#include <bamboo/core/bench.hpp>

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <fstream>
#include <string>

namespace bamboo::bench {

Counters& counters() {
    static Counters s;
    return s;
}

uint64_t peak_rss_kb() {
#if defined(__linux__)
    std::FILE* f = std::fopen("/proc/self/status", "r");
    if (!f) return 0;
    char line[256];
    uint64_t kb = 0;
    while (std::fgets(line, sizeof(line), f)) {
        if (std::sscanf(line, "VmHWM: %llu kB", reinterpret_cast<unsigned long long*>(&kb)) == 1)
            break;
    }
    std::fclose(f);
    return kb;
#else
    return 0;
#endif
}

double process_cpu_ms() {
    return 1000.0 * double(std::clock()) / double(CLOCKS_PER_SEC);
}

void report(const Snapshot& s) {
    char line[2048];
    const int n = std::snprintf(
        line, sizeof(line),
        "{\"event\":\"startup\","
        "\"total_ms\":%.2f,\"glfw_ms\":%.2f,\"text_ms\":%.2f,\"components_ms\":%.2f,"
        "\"build_ms\":%.2f,\"layout_ms\":%.2f,\"gpu_ms\":%.2f,\"device_ms\":%.2f,"
        "\"surface_ms\":%.2f,\"pipelines_ms\":%.2f,\"draw_ms\":%.2f,\"cpu_ms\":%.2f,"
        "\"nodes\":%llu,\"draw_calls\":%llu,\"rects\":%llu,\"glyphs\":%llu,\"images\":%llu,"
        "\"paint_ms\":%.2f,\"upload_ms\":%.2f,\"present_ms\":%.2f,"
        "\"gpu_bytes_uploaded\":%llu,\"gpu_textures\":%llu,\"gpu_buffers\":%llu,"
        "\"gpu_pipelines\":%llu,\"gpu_shader_modules\":%llu,\"baked_glyph_hits\":%llu,\"peak_rss_kb\":%llu}\n",
        s.total_ms, s.glfw_ms, s.text_ms, s.components_ms, s.build_ms, s.layout_ms,
        s.gpu_ms, s.device_ms, s.surface_ms, s.pipelines_ms, s.draw_ms, s.cpu_ms,
        (unsigned long long)s.nodes, (unsigned long long)s.draw_calls,
        (unsigned long long)s.rects, (unsigned long long)s.glyphs,
        (unsigned long long)s.images, s.paint_ms, s.upload_ms, s.present_ms,
        (unsigned long long)s.gpu_bytes_uploaded,
        (unsigned long long)s.gpu_textures, (unsigned long long)s.gpu_buffers,
        (unsigned long long)s.gpu_pipelines, (unsigned long long)s.gpu_shader_modules,
        (unsigned long long)s.baked_glyph_hits, (unsigned long long)s.peak_rss_kb);
    if (n <= 0) return;

    const char* path = std::getenv("BAMBOO_BENCH_OUT");
    if (path && *path) {
        std::ofstream out(path, std::ios::app);
        if (out) out << line;
    }
    if (std::getenv("BAMBOO_BENCH")) std::fprintf(stderr, "%s", line);
}

} // namespace bamboo::bench
