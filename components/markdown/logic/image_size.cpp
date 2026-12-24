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

#include "MarkdownLogic.hpp"

#include <cstdio>
#include <map>
#include <mutex>

namespace bamboo::markdown::detail {

namespace {

void shift_inlines(std::vector<Inline>& inlines, uint32_t d) {
    for (Inline& n : inlines) {
        n.range.begin += d;
        n.range.end += d;
        shift_inlines(n.children, d);
    }
}

uint32_t be16(const unsigned char* p) { return uint32_t(p[0]) << 8 | p[1]; }
uint32_t be32(const unsigned char* p) { return uint32_t(p[0]) << 24 | uint32_t(p[1]) << 16 | uint32_t(p[2]) << 8 | p[3]; }
uint32_t le16(const unsigned char* p) { return uint32_t(p[1]) << 8 | p[0]; }
uint32_t le24(const unsigned char* p) { return uint32_t(p[2]) << 16 | uint32_t(p[1]) << 8 | p[0]; }
uint32_t le32(const unsigned char* p) { return uint32_t(p[3]) << 24 | uint32_t(p[2]) << 16 | uint32_t(p[1]) << 8 | p[0]; }

bool read_size(const std::string& path, int& w, int& h) {
    std::FILE* f = std::fopen(path.c_str(), "rb");
    if (!f) return false;
    unsigned char head[32] = {};
    const size_t n = std::fread(head, 1, sizeof(head), f);
    bool ok = false;
    if (n >= 24 && head[0] == 0x89 && head[1] == 'P' && head[2] == 'N' && head[3] == 'G') {
        w = int(be32(head + 16));
        h = int(be32(head + 20));
        ok = true;
    } else if (n >= 10 && head[0] == 'G' && head[1] == 'I' && head[2] == 'F') {
        w = int(le16(head + 6));
        h = int(le16(head + 8));
        ok = true;
    } else if (n >= 26 && head[0] == 'B' && head[1] == 'M') {
        w = int(le32(head + 18));
        h = int(le32(head + 22));
        if (h < 0) h = -h;
        ok = true;
    } else if (n >= 30 && head[0] == 'R' && head[8] == 'W' && head[12] == 'V' && head[13] == 'P' && head[14] == '8') {
        if (head[15] == ' ') {
            w = int(le16(head + 26) & 0x3FFF);
            h = int(le16(head + 28) & 0x3FFF);
            ok = true;
        } else if (head[15] == 'L') {
            const uint32_t bits = le32(head + 21);
            w = int((bits & 0x3FFF) + 1);
            h = int(((bits >> 14) & 0x3FFF) + 1);
            ok = true;
        } else if (head[15] == 'X') {
            w = int(le24(head + 24) + 1);
            h = int(le24(head + 27) + 1);
            ok = true;
        }
    } else if (n >= 4 && head[0] == 0xFF && head[1] == 0xD8) {
        std::fseek(f, 2, SEEK_SET);
        unsigned char seg[9];
        while (std::fread(seg, 1, 4, f) == 4) {
            if (seg[0] != 0xFF) break;
            const unsigned char marker = seg[1];
            const uint32_t len = be16(seg + 2);
            const bool sof = (marker >= 0xC0 && marker <= 0xCF) && marker != 0xC4 && marker != 0xC8 && marker != 0xCC;
            if (sof) {
                if (std::fread(seg, 1, 5, f) != 5) break;
                h = int(be16(seg + 1));
                w = int(be16(seg + 3));
                ok = true;
                break;
            }
            if (len < 2) break;
            std::fseek(f, long(len) - 2, SEEK_CUR);
        }
    }
    std::fclose(f);
    return ok && w > 0 && h > 0;
}

} // namespace

void shift_ranges(std::vector<Block>& blocks, uint32_t d) {
    for (Block& b : blocks) {
        b.range.begin += d;
        b.range.end += d;
        if (b.task >= 0) b.task_offset += d;
        shift_inlines(b.inlines, d);
        for (auto& row : b.rows) {
            for (TableCell& c : row) {
                c.range.begin += d;
                c.range.end += d;
                shift_inlines(c.content, d);
            }
        }
        shift_ranges(b.children, d);
    }
}

bool image_size(const std::string& path, int& width, int& height) {
    static std::mutex mutex;
    static std::map<std::string, std::pair<int, int>, std::less<>> cache;
    std::lock_guard<std::mutex> lock(mutex);
    if (auto it = cache.find(path); it != cache.end()) {
        width = it->second.first;
        height = it->second.second;
        return width > 0;
    }
    int w = 0, h = 0;
    const bool ok = read_size(path, w, h);
    cache[path] = {ok ? w : 0, ok ? h : 0};
    width = w;
    height = h;
    return ok;
}

} // namespace bamboo::markdown::detail