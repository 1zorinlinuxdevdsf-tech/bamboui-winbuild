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

#include "mirror_buffer.hpp"

#if defined(_WIN32)

#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

namespace bamboo::render {

MirrorBuffer::~MirrorBuffer() { reset(); }

bool MirrorBuffer::assign(std::size_t n) {
    reset();
    if (n == 0) return true;
    void* p = ::VirtualAlloc(nullptr, n, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
    if (!p) return false;
    m_ptr = static_cast<uint8_t*>(p);
    m_len = n;
    return true;
}

void MirrorBuffer::reset() {
    if (m_ptr) {
        ::VirtualFree(m_ptr, 0, MEM_RELEASE);
        m_ptr = nullptr;
        m_len = 0;
    }
}

void MirrorBuffer::rezero() {
    if (!m_ptr || m_len == 0) return;
    if (::VirtualFree(m_ptr, m_len, MEM_DECOMMIT) &&
        ::VirtualAlloc(m_ptr, m_len, MEM_COMMIT, PAGE_READWRITE)) {
        return;
    }
    // Decommit may have succeeded while recommit failed: drop the range
    // and reserve fresh demand-zero pages.
    const std::size_t n = m_len;
    reset();
    assign(n);
}

} // namespace bamboo::render

#endif
