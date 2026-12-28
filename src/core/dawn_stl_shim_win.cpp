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

#include <cstdint>
#include <cstring>

// The prebuilt Dawn static library for Windows (built with MSVC) references
// these MSVC STL algorithm helper symbols for a few template instantiations.
// The corresponding CRT archive is not part of the distribution, so provide
// them here. (The Linux cross build gets the same helpers from
// src/core/sse_intrinsics_shim.c; this file is only compiled on native
// Windows.)
// Newer MSVC STL versions (VS 2026 / 14.50+, _MSC_VER >= 1950) already export
// these helpers from msvcprt.lib; defining them here would cause duplicate
// symbol link errors. Only provide the shim for older toolchains that lack
// them.
#if !defined(_MSC_VER) || _MSC_VER < 1950
extern "C" {

static const void* min_max_element(const void* first, const void* last,
                                   unsigned elem_size, unsigned width,
                                   bool want_max) {
    const auto* bytes = static_cast<const unsigned char*>(first);
    const auto* end = static_cast<const unsigned char*>(last);
    if (elem_size == 0 || bytes >= end) return first;
    const unsigned char* best = bytes;
    for (bytes += elem_size; bytes < end; bytes += elem_size) {
        if (width == 8) {
            std::uint64_t a = 0, b = 0;
            std::memcpy(&a, bytes, sizeof(a));
            std::memcpy(&b, best, sizeof(b));
            if (want_max ? (a > b) : (a < b)) best = bytes;
        } else {
            std::uint32_t a = 0, b = 0;
            std::memcpy(&a, bytes, sizeof(a));
            std::memcpy(&b, best, sizeof(b));
            if (want_max ? (a > b) : (a < b)) best = bytes;
        }
    }
    return best;
}

const void* __std_max_element_4u(const void* first, const void* last,
                                 unsigned elem_size) {
    return min_max_element(first, last, elem_size, 4, true);
}

const void* __std_min_element_4u(const void* first, const void* last,
                                 unsigned elem_size) {
    return min_max_element(first, last, elem_size, 4, false);
}

const void* __std_min_element_8u(const void* first, const void* last,
                                 unsigned elem_size) {
    return min_max_element(first, last, elem_size, 8, false);
}

void* __std_rotate(void* first, void* middle, void* last, unsigned elem_size) {
    if (elem_size == 0) return first;
    unsigned char* f = static_cast<unsigned char*>(first);
    unsigned char* m = static_cast<unsigned char*>(middle);
    unsigned char* l = static_cast<unsigned char*>(last);
    if (f >= m || m >= l) return first;
    auto reverse_range = [elem_size](unsigned char* a, unsigned char* b) {
        if (a >= b) return;
        --b;
        while (a < b) {
            for (unsigned i = 0; i < elem_size; ++i) {
                const unsigned char tmp = a[i];
                a[i] = b[i];
                b[i] = tmp;
            }
            a += elem_size;
            if (a >= b) break;
            b -= elem_size;
        }
    };
    reverse_range(f, m);
    reverse_range(m, l);
    reverse_range(f, l);
    const std::size_t count = std::size_t((l - f) / elem_size);
    const std::size_t left = std::size_t((m - f) / elem_size);
    return f + (count - left) * elem_size;
}

static void* unique_impl(void* first, void* last, unsigned elem_size) {
    unsigned char* f = static_cast<unsigned char*>(first);
    unsigned char* l = static_cast<unsigned char*>(last);
    if (elem_size == 0 || f >= l) return first;
    unsigned char* out = f + elem_size;
    for (unsigned char* p = f + elem_size; p < l; p += elem_size) {
        if (std::memcmp(p, out - elem_size, elem_size) != 0) {
            if (out != p) std::memmove(out, p, elem_size);
            out += elem_size;
        }
    }
    return out;
}

void* __std_unique_4(void* first, void* last, unsigned elem_size) {
    return unique_impl(first, last, elem_size);
}

void* __std_unique_8(void* first, void* last, unsigned elem_size) {
    return unique_impl(first, last, elem_size);
}

} // extern "C"
#endif // _MSC_VER < 1950
