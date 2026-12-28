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

#include "unicode.hpp"

#include <algorithm>
#include <cstring>

#include "entities_data.inc"
#include "unicode_data.inc"
#include "unicode_word_data.inc"

namespace bamboo::markdown::detail {

bool is_surrogate(uint32_t cp) { return cp >= 0xD800 && cp <= 0xDFFF; }
bool is_unicode_scalar(uint32_t cp) {
    return cp <= 0x10FFFF && !is_surrogate(cp);
}

Utf8Char decode_utf8(std::string_view s, size_t i) {
    if (i >= s.size()) return {};
    const unsigned char b0 = static_cast<unsigned char>(s[i]);
    if (b0 < 0x80) return {b0, 1, true};
    auto continuation = [&](size_t at) -> bool {
        return at < s.size() && (static_cast<unsigned char>(s[at]) & 0xC0) == 0x80;
    };
    if ((b0 & 0xE0) == 0xC0) {
        if (!continuation(i + 1)) return {};
        const uint32_t cp = (uint32_t(b0 & 0x1F) << 6) |
                            uint32_t(static_cast<unsigned char>(s[i + 1]) & 0x3F);
        if (cp < 0x80) return {};
        return {cp, 2, true};
    }
    if ((b0 & 0xF0) == 0xE0) {
        if (!continuation(i + 1) || !continuation(i + 2)) return {};
        const uint32_t cp = (uint32_t(b0 & 0x0F) << 12) |
                            (uint32_t(static_cast<unsigned char>(s[i + 1]) & 0x3F) << 6) |
                            uint32_t(static_cast<unsigned char>(s[i + 2]) & 0x3F);
        if (cp < 0x800 || is_surrogate(cp)) return {};
        return {cp, 3, true};
    }
    if ((b0 & 0xF8) == 0xF0) {
        if (!continuation(i + 1) || !continuation(i + 2) || !continuation(i + 3)) return {};
        const uint32_t cp = (uint32_t(b0 & 0x07) << 18) |
                            (uint32_t(static_cast<unsigned char>(s[i + 1]) & 0x3F) << 12) |
                            (uint32_t(static_cast<unsigned char>(s[i + 2]) & 0x3F) << 6) |
                            uint32_t(static_cast<unsigned char>(s[i + 3]) & 0x3F);
        if (cp < 0x10000 || cp > 0x10FFFF) return {};
        return {cp, 4, true};
    }
    return {};
}

void append_utf8(std::string& out, uint32_t cp) {
    if (!is_unicode_scalar(cp) || cp == 0) cp = 0xFFFD;
    if (cp < 0x80) {
        out.push_back(char(cp));
    } else if (cp < 0x800) {
        out.push_back(char(0xC0 | (cp >> 6)));
        out.push_back(char(0x80 | (cp & 0x3F)));
    } else if (cp < 0x10000) {
        out.push_back(char(0xE0 | (cp >> 12)));
        out.push_back(char(0x80 | ((cp >> 6) & 0x3F)));
        out.push_back(char(0x80 | (cp & 0x3F)));
    } else {
        out.push_back(char(0xF0 | (cp >> 18)));
        out.push_back(char(0x80 | ((cp >> 12) & 0x3F)));
        out.push_back(char(0x80 | ((cp >> 6) & 0x3F)));
        out.push_back(char(0x80 | (cp & 0x3F)));
    }
}

namespace {

const char* lookup_case_ptr(const CaseEntry* table, size_t count, uint32_t cp) {
    size_t lo = 0, hi = count;
    while (lo < hi) {
        const size_t mid = lo + (hi - lo) / 2;
        if (table[mid].cp < cp) lo = mid + 1;
        else if (table[mid].cp > cp) hi = mid;
        else return table[mid].out;
    }
    return nullptr;
}

std::string map_case(std::string_view text, const CaseEntry* table, size_t count) {
    std::string out;
    out.reserve(text.size());
    for (size_t i = 0; i < text.size();) {
        const Utf8Char c = decode_utf8(text, i);
        if (!c.valid) {
            append_utf8(out, 0xFFFD);
            i += 1;
            continue;
        }
        if (c.cp >= 'A' && c.cp <= 'Z') {
            out.push_back(char(c.cp - 'A' + 'a'));
        } else if (const char* mapped = lookup_case_ptr(table, count, c.cp)) {
            out += mapped;
        } else {
            out.append(text.substr(i, c.len));
        }
        i += c.len;
    }
    return out;
}

} // namespace

std::string unicode_lower(std::string_view text) {
    std::string out;
    out.reserve(text.size());
    for (size_t i = 0; i < text.size();) {
        const Utf8Char c = decode_utf8(text, i);
        if (!c.valid) {
            append_utf8(out, 0xFFFD);
            i += 1;
            continue;
        }
        if (c.cp >= 'A' && c.cp <= 'Z') {
            out.push_back(char(c.cp - 'A' + 'a'));
        } else if (const char* mapped = lookup_case_ptr(kUnicodeLower, kUnicodeLowerCount, c.cp)) {
            out += mapped;
        } else {
            out.append(text.substr(i, c.len));
        }
        i += c.len;
    }
    return out;
}

std::string unicode_casefold(std::string_view text) {
    return map_case(text, kUnicodeCaseFold, kUnicodeCaseFoldCount);
}

bool unicode_is_word(uint32_t cp) {
    size_t lo = 0, hi = kUnicodeWordRangeCount;
    while (lo < hi) {
        const size_t mid = lo + (hi - lo) / 2;
        if (kUnicodeWordRanges[mid].end < cp) lo = mid + 1;
        else if (kUnicodeWordRanges[mid].begin > cp) hi = mid;
        else return true;
    }
    return false;
}

bool unicode_is_space(uint32_t cp) {
    if (cp == ' ' || cp == '\t' || cp == '\n' || cp == '\r' || cp == '\f' || cp == '\v') return true;
    if (cp == 0x85 || cp == 0xA0 || cp == 0x1680 || cp == 0x2028 || cp == 0x2029 ||
        cp == 0x202F || cp == 0x205F || cp == 0x3000) return true;
    return cp >= 0x2000 && cp <= 0x200A;
}

bool decode_entity(std::string_view s, size_t& i, std::string& out) {
    if (i >= s.size() || s[i] != '&') return false;
    const size_t semi = s.find(';', i + 1);
    if (semi == std::string_view::npos || semi - i > 64) return false;
    const std::string_view name = s.substr(i + 1, semi - i - 1);
    if (name.empty()) return false;
    if (name[0] == '#') {
        uint32_t cp = 0;
        const bool hex = name.size() > 1 && (name[1] == 'x' || name[1] == 'X');
        const std::string_view digits = name.substr(hex ? 2 : 1);
        if (digits.empty() || digits.size() > 8) return false;
        for (char c : digits) {
            int v = -1;
            if (c >= '0' && c <= '9') v = c - '0';
            else if (hex && c >= 'a' && c <= 'f') v = c - 'a' + 10;
            else if (hex && c >= 'A' && c <= 'F') v = c - 'A' + 10;
            if (v < 0) return false;
            cp = cp * (hex ? 16u : 10u) + uint32_t(v);
            if (cp > 0x10FFFF) break;
        }
        if (cp == 0 || cp > 0x10FFFF || is_surrogate(cp)) cp = 0xFFFD;
        append_utf8(out, cp);
        i = semi + 1;
        return true;
    }
    size_t lo = 0, hi = kHtml5EntityCount;
    while (lo < hi) {
        const size_t mid = lo + (hi - lo) / 2;
        const int cmp = std::string_view(kHtml5Entities[mid].name).compare(name);
        if (cmp < 0) lo = mid + 1;
        else if (cmp > 0) hi = mid;
        else {
            out += kHtml5Entities[mid].value;
            i = semi + 1;
            return true;
        }
    }
    return false;
}

std::string percent_decode(std::string_view text) {
    std::string out;
    out.reserve(text.size());
    auto hex = [](char c) -> int {
        if (c >= '0' && c <= '9') return c - '0';
        if (c >= 'a' && c <= 'f') return c - 'a' + 10;
        if (c >= 'A' && c <= 'F') return c - 'A' + 10;
        return -1;
    };
    for (size_t i = 0; i < text.size(); ++i) {
        if (text[i] == '%' && i + 2 < text.size()) {
            const int a = hex(text[i + 1]), b = hex(text[i + 2]);
            if (a >= 0 && b >= 0) {
                out.push_back(char((a << 4) | b));
                i += 2;
                continue;
            }
        }
        out.push_back(text[i]);
    }
    return out;
}

std::string base64_decode(std::string_view text) {
    static constexpr int8_t kTable[256] = {
        -1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,
        -1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,
        -1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,62,-1,-1,-1,63,
        52,53,54,55,56,57,58,59,60,61,-1,-1,-1,-1,-1,-1,
        -1,0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,
        15,16,17,18,19,20,21,22,23,24,25,-1,-1,-1,-1,-1,
        -1,26,27,28,29,30,31,32,33,34,35,36,37,38,39,40,
        41,42,43,44,45,46,47,48,49,50,51,-1,-1,-1,-1,-1,
        -1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,
        -1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,
        -1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,
        -1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,
        -1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,
        -1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,
        -1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,
        -1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1};
    std::string out;
    out.reserve(text.size() * 3 / 4);
    uint32_t buffer = 0;
    int bits = 0;
    for (unsigned char c : text) {
        if (c == '=') break;
        const int v = kTable[c];
        if (v < 0) continue;
        buffer = (buffer << 6) | uint32_t(v);
        bits += 6;
        if (bits >= 8) {
            bits -= 8;
            out.push_back(char((buffer >> bits) & 0xFF));
        }
    }
    return out;
}

} // namespace bamboo::markdown::detail
