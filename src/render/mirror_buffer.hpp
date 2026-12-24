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

#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>
#if defined(__linux__)
#include <sys/mman.h>
#endif

namespace bamboo::render {

#if defined(__linux__)
// Lazily-paged atlas mirror: the full-size buffer is mmap-ed untouched, so
// only rows that actually receive glyphs become resident. Value-initializing
// a std::vector would fault in the whole 16MB (2048x2048 RGBA) at startup
// even for a nearly-empty atlas.
class MirrorBuffer {
public:
    ~MirrorBuffer() { reset(); }
    MirrorBuffer(const MirrorBuffer&) = delete;
    MirrorBuffer& operator=(const MirrorBuffer&) = delete;
    MirrorBuffer() = default;
    bool assign(std::size_t n) {
        reset();
        if (n == 0) return true;
        void* p = mmap(nullptr, n, PROT_READ | PROT_WRITE,
                       MAP_PRIVATE | MAP_ANONYMOUS | MAP_NORESERVE, -1, 0);
        if (p == MAP_FAILED) return false;
        m_ptr = static_cast<uint8_t*>(p);
        m_len = n;
        return true;
    }
    void reset() {
        if (m_ptr) {
            munmap(m_ptr, m_len);
            m_ptr = nullptr;
            m_len = 0;
        }
    }
    uint8_t* data() { return m_ptr; }
    const uint8_t* data() const { return m_ptr; }
    uint8_t* begin() { return m_ptr; }
    uint8_t* end() { return m_ptr + m_len; }
    const uint8_t* begin() const { return m_ptr; }
    const uint8_t* end() const { return m_ptr + m_len; }
    // Back to untouched zero pages: remapping is cheaper than writing zeros
    // over every previously faulted row.
    void rezero() { assign(m_len); }
    std::size_t size() const { return m_len; }
    bool empty() const { return m_len == 0; }

private:
    uint8_t* m_ptr = nullptr;
    std::size_t m_len = 0;
};
#elif defined(_WIN32)
// Same lazy commit on Windows: VirtualAlloc reserves and commits the range,
// but the OS backs and zeroes its pages only on first touch, so an almost
// empty 16 MB atlas mirror does not fault in the whole buffer at startup
// (the previous std::vector zero-filled it eagerly). rezero() decommits and
// recommits the same range so cleared pages become demand-zero again instead
// of writing zeros across every previously used row. The three mutating
// methods live in mirror_buffer.cpp so Windows headers never leak into the
// renderer/public include chain.
class MirrorBuffer {
public:
    ~MirrorBuffer();
    MirrorBuffer(const MirrorBuffer&) = delete;
    MirrorBuffer& operator=(const MirrorBuffer&) = delete;
    MirrorBuffer() = default;
    bool assign(std::size_t n);
    void reset();
    uint8_t* data() { return m_ptr; }
    const uint8_t* data() const { return m_ptr; }
    uint8_t* begin() { return m_ptr; }
    uint8_t* end() { return m_ptr + m_len; }
    const uint8_t* begin() const { return m_ptr; }
    const uint8_t* end() const { return m_ptr + m_len; }
    void rezero();
    std::size_t size() const { return m_len; }
    bool empty() const { return m_len == 0; }

private:
    uint8_t* m_ptr = nullptr;
    std::size_t m_len = 0;
};
#else
class MirrorBuffer {
public:
    bool assign(std::size_t n) { m_buf.assign(n, 0); return true; }
    void reset() { m_buf.clear(); }
    uint8_t* data() { return m_buf.data(); }
    const uint8_t* data() const { return m_buf.data(); }
    uint8_t* begin() { return m_buf.data(); }
    uint8_t* end() { return m_buf.data() + m_buf.size(); }
    const uint8_t* begin() const { return m_buf.data(); }
    const uint8_t* end() const { return m_buf.data() + m_buf.size(); }
    void rezero() { std::fill(m_buf.begin(), m_buf.end(), uint8_t(0)); }
    std::size_t size() const { return m_buf.size(); }
    bool empty() const { return m_buf.empty(); }

private:
    std::vector<uint8_t> m_buf;
};
#endif

} // namespace bamboo::render
