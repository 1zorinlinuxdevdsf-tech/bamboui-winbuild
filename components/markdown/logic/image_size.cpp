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

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <list>
#include <mutex>
#include <sstream>
#include <unordered_map>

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
    unsigned char head[64] = {};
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
    } else if (n >= 30 && head[0] == 'R' && head[8] == 'W' && head[12] == 'V' &&
               head[13] == 'P' && head[14] == '8') {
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
            const bool sof = (marker >= 0xC0 && marker <= 0xCF) && marker != 0xC4 &&
                             marker != 0xC8 && marker != 0xCC;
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
    } else if (n >= 2) {
        // SVG: parse a limited text prefix.
        std::fclose(f);
        std::string text;
        if (read_text_limited(path, 512 * 1024, text)) {
            int sw = 0, sh = 0;
            if (svg_dimensions(text, sw, sh)) {
                w = sw;
                h = sh;
                return true;
            }
        }
        return false;
    }
    std::fclose(f);
    return ok && w > 0 && h > 0;
}

struct SizeCache {
    std::mutex mutex;
    struct Entry {
        std::string path;
        int w = 0;
        int h = 0;
    };
    std::list<Entry> lru;
    std::unordered_map<std::string, std::list<Entry>::iterator> index;
    static constexpr size_t kMax = 256;
};

SizeCache& size_cache() {
    static SizeCache cache;
    return cache;
}

} // namespace

void shift_ranges(std::vector<Block>& blocks, uint32_t d) {
    for (Block& b : blocks) {
        b.range.begin += d;
        b.range.end += d;
        b.content_offset += d;
        if (b.task >= 0) b.task_offset += d;
        shift_inlines(b.inlines, d);
        for (auto& row : b.rows) {
            for (TableCell& c : row) {
                c.range.begin += d;
                c.range.end += d;
                c.content_offset += d;
                shift_inlines(c.content, d);
            }
        }
        shift_ranges(b.children, d);
    }
}

bool image_size(const std::string& path, int& width, int& height) {
    SizeCache& cache = size_cache();
    {
        std::lock_guard<std::mutex> lock(cache.mutex);
        const auto it = cache.index.find(path);
        if (it != cache.index.end()) {
            width = it->second->w;
            height = it->second->h;
            cache.lru.splice(cache.lru.begin(), cache.lru, it->second);
            return width > 0;
        }
    }
    int w = 0, h = 0;
    const bool ok = read_size(path, w, h);
    {
        std::lock_guard<std::mutex> lock(cache.mutex);
        if (!cache.index.count(path)) {
            cache.lru.push_front(SizeCache::Entry{path, ok ? w : 0, ok ? h : 0});
            cache.index[path] = cache.lru.begin();
            while (cache.lru.size() > SizeCache::kMax) {
                cache.index.erase(cache.lru.back().path);
                cache.lru.pop_back();
            }
        }
    }
    width = w;
    height = h;
    return ok;
}

bool read_text_limited(const std::string& path, size_t max_bytes, std::string& out) {
    std::ifstream in(path, std::ios::binary);
    if (!in) return false;
    in.seekg(0, std::ios::end);
    const std::streamoff size = in.tellg();
    if (size < 0 || static_cast<size_t>(size) > max_bytes) return false;
    in.seekg(0, std::ios::beg);
    out.assign(static_cast<size_t>(size), '\0');
    if (size > 0 && !in.read(out.data(), size)) return false;
    return true;
}

bool svg_dimensions(std::string_view svg, int& width, int& height) {
    const size_t tag = svg.find("<svg");
    if (tag == std::string_view::npos) return false;
    const size_t end = svg.find('>', tag);
    if (end == std::string_view::npos) return false;
    const std::string_view tag_text = svg.substr(tag, end - tag);
    auto attr = [&](std::string_view name) -> std::string_view {
        size_t pos = 0;
        while ((pos = tag_text.find(name, pos)) != std::string_view::npos) {
            const bool boundary = pos == 0 || tag_text[pos - 1] == ' ' || tag_text[pos - 1] == '\t' ||
                                  tag_text[pos - 1] == '\n';
            const size_t after = pos + name.size();
            if (!boundary || after >= tag_text.size() || tag_text[after] != '=') {
                pos = after;
                continue;
            }
            size_t v = after + 1;
            while (v < tag_text.size() && (tag_text[v] == ' ' || tag_text[v] == '\t')) ++v;
            if (v >= tag_text.size()) return {};
            const char q = tag_text[v];
            if (q != '"' && q != '\'') return {};
            const size_t b = ++v;
            const size_t e = tag_text.find(q, b);
            if (e == std::string_view::npos) return {};
            return tag_text.substr(b, e - b);
        }
        return {};
    };
    auto number = [](std::string_view v) -> float {
        std::string s(v);
        char* end = nullptr;
        const float f = std::strtof(s.c_str(), &end);
        return end && end != s.c_str() ? f : 0.0f;
    };
    float w = number(attr("width"));
    float h = number(attr("height"));
    if (w > 0 && h > 0) {
        width = int(w + 0.5f);
        height = int(h + 0.5f);
        return true;
    }
    const std::string_view viewbox = attr("viewBox");
    if (!viewbox.empty()) {
        std::string s(viewbox);
        std::istringstream in(s);
        float x = 0, y = 0, vw = 0, vh = 0;
        if (in >> x >> y >> vw >> vh && vw > 0 && vh > 0) {
            width = int(vw + 0.5f);
            height = int(vh + 0.5f);
            return true;
        }
    }
    return false;
}

uint64_t file_size_bytes(const std::string& path) {
    std::FILE* f = std::fopen(path.c_str(), "rb");
    if (!f) return 0;
    std::fseek(f, 0, SEEK_END);
    const long pos = std::ftell(f);
    std::fclose(f);
    return pos > 0 ? uint64_t(pos) : 0;
}

} // namespace bamboo::markdown::detail
