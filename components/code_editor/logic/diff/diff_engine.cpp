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

#include "diff_engine.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <limits>
#include <string>
#include <utility>
#include <vector>

namespace bamboo::code_editor::logic::diff {

namespace {

struct Token {
    uint32_t start = 0;
    uint32_t end = 0;
};

struct DiffOp {
    char kind = ' '; // '=', '-', '+'
    uint32_t old_line = 0; // 1-based, 0 when absent
    uint32_t new_line = 0;
};

struct SplitRef {
    uint32_t old_index = UINT32_MAX;
    uint32_t new_index = UINT32_MAX;
};

size_t utf8_next(std::string_view text, size_t pos, uint32_t& cp) {
    const unsigned char c = static_cast<unsigned char>(text[pos]);
    if (c < 0x80) {
        cp = c;
        return 1;
    }
    int extra = 0;
    uint32_t value = 0;
    if ((c & 0xE0) == 0xC0) {
        extra = 1;
        value = c & 0x1F;
    } else if ((c & 0xF0) == 0xE0) {
        extra = 2;
        value = c & 0x0F;
    } else if ((c & 0xF8) == 0xF0) {
        extra = 3;
        value = c & 0x07;
    } else {
        cp = c;
        return 1;
    }
    if (pos + size_t(extra) >= text.size()) {
        cp = c;
        return 1;
    }
    for (int k = 0; k < extra; ++k) {
        const unsigned char cont = static_cast<unsigned char>(text[pos + 1 + size_t(k)]);
        if ((cont & 0xC0) != 0x80) {
            cp = c;
            return 1;
        }
        value = (value << 6) | (cont & 0x3F);
    }
    cp = value;
    return size_t(extra) + 1;
}

bool is_space_cp(uint32_t cp) {
    return cp == ' ' || cp == '\t' || cp == '\r' || cp == '\n' || cp == 0xA0;
}

bool is_word_cp(uint32_t cp) {
    return cp == '_' || (cp >= 'a' && cp <= 'z') || (cp >= 'A' && cp <= 'Z') ||
           (cp >= '0' && cp <= '9') || (cp >= 0x80 && !is_space_cp(cp));
}

std::vector<Token> tokenize(std::string_view text) {
    std::vector<Token> out;
    size_t i = 0;
    while (i < text.size()) {
        uint32_t cp = 0;
        const size_t len = utf8_next(text, i, cp);
        if (is_space_cp(cp)) {
            size_t j = i + len;
            while (j < text.size()) {
                uint32_t next = 0;
                const size_t step = utf8_next(text, j, next);
                if (!is_space_cp(next)) break;
                j += step;
            }
            out.push_back({uint32_t(i), uint32_t(j)});
            i = j;
        } else if (is_word_cp(cp)) {
            size_t j = i + len;
            while (j < text.size()) {
                uint32_t next = 0;
                const size_t step = utf8_next(text, j, next);
                if (!is_word_cp(next)) break;
                j += step;
            }
            out.push_back({uint32_t(i), uint32_t(j)});
            i = j;
        } else {
            out.push_back({uint32_t(i), uint32_t(i + len)});
            i += len;
        }
    }
    return out;
}

bool token_equal(std::string_view a, const Token& ta, std::string_view b, const Token& tb) {
    const size_t la = ta.end - ta.start;
    const size_t lb = tb.end - tb.start;
    return la == lb && std::memcmp(a.data() + ta.start, b.data() + tb.start, la) == 0;
}

struct LcsFlags {
    std::vector<uint8_t> old_equal;
    std::vector<uint8_t> new_equal;
    bool computed = false;
};

LcsFlags token_lcs(std::string_view a, const std::vector<Token>& ta, std::string_view b,
                   const std::vector<Token>& tb, size_t budget) {
    LcsFlags out;
    out.old_equal.assign(ta.size(), 0);
    out.new_equal.assign(tb.size(), 0);
    const size_t n = ta.size();
    const size_t m = tb.size();
    if (n == 0 || m == 0) {
        out.computed = true;
        return out;
    }
    if ((n + 1) > budget / (m + 1)) return out;
    const size_t width = m + 1;
    std::vector<uint32_t> dp((n + 1) * width, 0);
    for (size_t i = n; i-- > 0;) {
        for (size_t j = m; j-- > 0;) {
            if (token_equal(a, ta[i], b, tb[j])) {
                dp[i * width + j] = 1 + dp[(i + 1) * width + (j + 1)];
            } else {
                dp[i * width + j] =
                    std::max(dp[(i + 1) * width + j], dp[i * width + (j + 1)]);
            }
        }
    }
    size_t i = 0;
    size_t j = 0;
    while (i < n && j < m) {
        if (token_equal(a, ta[i], b, tb[j])) {
            out.old_equal[i] = 1;
            out.new_equal[j] = 1;
            ++i;
            ++j;
        } else if (dp[(i + 1) * width + j] >= dp[i * width + (j + 1)]) {
            ++i;
        } else {
            ++j;
        }
    }
    out.computed = true;
    return out;
}

float line_similarity(std::string_view a, std::string_view b) {
    if (a == b) return 1.0f;
    if (a.empty() && b.empty()) return 1.0f;
    if (a.empty() || b.empty()) return 0.0f;
    const std::vector<Token> ta = tokenize(a);
    const std::vector<Token> tb = tokenize(b);
    const size_t n = ta.size();
    const size_t m = tb.size();
    if (n == 0 || m == 0) return 0.0f;
    if ((n + 1) <= 2048 / (m + 1)) {
        const size_t width = m + 1;
        std::vector<uint32_t> dp((n + 1) * width, 0);
        for (size_t i = n; i-- > 0;) {
            for (size_t j = m; j-- > 0;) {
                if (token_equal(a, ta[i], b, tb[j])) {
                    dp[i * width + j] = 1 + dp[(i + 1) * width + (j + 1)];
                } else {
                    dp[i * width + j] =
                        std::max(dp[(i + 1) * width + j], dp[i * width + (j + 1)]);
                }
            }
        }
        return float(2.0 * double(dp[0]) / double(n + m));
    }
    size_t prefix = 0;
    const size_t limit = std::min(a.size(), b.size());
    while (prefix < limit && a[prefix] == b[prefix]) ++prefix;
    size_t suffix = 0;
    while (suffix < limit - prefix && a[a.size() - 1 - suffix] == b[b.size() - 1 - suffix]) {
        ++suffix;
    }
    return float(double(prefix + suffix) / double(std::max(a.size(), b.size())));
}

void word_changes(std::string_view old_text, std::string_view new_text,
                  std::vector<std::pair<uint32_t, uint32_t>>& old_changes,
                  std::vector<std::pair<uint32_t, uint32_t>>& new_changes) {
    old_changes.clear();
    new_changes.clear();
    if (old_text == new_text) return;
    const std::vector<Token> ta = tokenize(old_text);
    const std::vector<Token> tb = tokenize(new_text);
    if (ta.empty()) {
        if (!new_text.empty()) new_changes.push_back({0, uint32_t(new_text.size())});
        return;
    }
    if (tb.empty()) {
        if (!old_text.empty()) old_changes.push_back({0, uint32_t(old_text.size())});
        return;
    }
    LcsFlags flags = token_lcs(old_text, ta, new_text, tb, 250000);
    if (!flags.computed) {
        if (!old_text.empty()) old_changes.push_back({0, uint32_t(old_text.size())});
        if (!new_text.empty()) new_changes.push_back({0, uint32_t(new_text.size())});
        return;
    }
    int64_t old_first = -1;
    int64_t old_last = -1;
    int64_t new_first = -1;
    int64_t new_last = -1;
    for (size_t i = 0; i < ta.size(); ++i) {
        if (!flags.old_equal[i]) {
            if (old_first < 0) old_first = int64_t(i);
            old_last = int64_t(i);
        }
    }
    for (size_t i = 0; i < tb.size(); ++i) {
        if (!flags.new_equal[i]) {
            if (new_first < 0) new_first = int64_t(i);
            new_last = int64_t(i);
        }
    }
    if (old_first >= 0) {
        old_changes.push_back({ta[size_t(old_first)].start, ta[size_t(old_last)].end});
    }
    if (new_first >= 0) {
        new_changes.push_back({tb[size_t(new_first)].start, tb[size_t(new_last)].end});
    }
}

std::vector<SplitRef> pair_block(const std::vector<uint32_t>& removed,
                                 const std::vector<uint32_t>& added,
                                 const CodeDiffHunk& hunk) {
    std::vector<SplitRef> out;
    const size_t nr = removed.size();
    const size_t na = added.size();
    if (nr == 0 || na == 0) {
        for (uint32_t idx : removed) out.push_back({idx, UINT32_MAX});
        for (uint32_t idx : added) out.push_back({UINT32_MAX, idx});
        return out;
    }
    constexpr float kPairThreshold = 0.25f;
    if (nr * na > 30000) {
        const size_t k = std::min(nr, na);
        for (size_t i = 0; i < k; ++i) out.push_back({removed[i], added[i]});
        for (size_t i = k; i < nr; ++i) out.push_back({removed[i], UINT32_MAX});
        for (size_t i = k; i < na; ++i) out.push_back({UINT32_MAX, added[i]});
        return out;
    }
    std::vector<float> sims(nr * na, 0.0f);
    for (size_t i = 0; i < nr; ++i) {
        const std::string& a = hunk.lines[removed[i]].text;
        for (size_t j = 0; j < na; ++j) {
            const std::string& b = hunk.lines[added[j]].text;
            sims[i * na + j] = line_similarity(a, b);
        }
    }
    const size_t width = na + 1;
    std::vector<float> dp((nr + 1) * width, 0.0f);
    std::vector<uint8_t> choice((nr + 1) * width, 0);
    for (size_t i = nr; i-- > 0;) {
        for (size_t j = na; j-- > 0;) {
            float best = dp[(i + 1) * width + j];
            uint8_t pick = 1; // skip old
            const float skip_new = dp[i * width + (j + 1)];
            if (skip_new > best) {
                best = skip_new;
                pick = 2; // skip new
            }
            const float s = sims[i * na + j];
            if (s >= kPairThreshold) {
                const float paired = s + dp[(i + 1) * width + (j + 1)];
                if (paired >= best) {
                    best = paired;
                    pick = 3;
                }
            }
            dp[i * width + j] = best;
            choice[i * width + j] = pick;
        }
    }
    size_t i = 0;
    size_t j = 0;
    while (i < nr || j < na) {
        if (i < nr && j < na && choice[i * width + j] == 3) {
            out.push_back({removed[i], added[j]});
            ++i;
            ++j;
        } else if (i < nr && (j >= na || choice[i * width + j] == 1)) {
            out.push_back({removed[i], UINT32_MAX});
            ++i;
        } else {
            out.push_back({UINT32_MAX, added[j]});
            ++j;
        }
    }
    return out;
}

std::vector<DiffOp> diff_ops(const std::vector<std::string>& a,
                             const std::vector<std::string>& b) {
    std::vector<DiffOp> ops;
    size_t prefix = 0;
    while (prefix < a.size() && prefix < b.size() && a[prefix] == b[prefix]) ++prefix;
    for (size_t i = 0; i < prefix; ++i) {
        ops.push_back({'=', uint32_t(i + 1), uint32_t(i + 1)});
    }
    size_t suffix = 0;
    while (suffix < a.size() - prefix && suffix < b.size() - prefix &&
           a[a.size() - 1 - suffix] == b[b.size() - 1 - suffix]) {
        ++suffix;
    }
    const size_t na = a.size() - prefix - suffix;
    const size_t nb = b.size() - prefix - suffix;
    constexpr size_t kCellBudget = 4000000;
    if (na > 0 || nb > 0) {
        if ((na + 1) > kCellBudget / (nb + 1)) {
            for (size_t i = 0; i < na; ++i) {
                ops.push_back({'-', uint32_t(prefix + i + 1), 0});
            }
            for (size_t j = 0; j < nb; ++j) {
                ops.push_back({'+', 0, uint32_t(prefix + j + 1)});
            }
        } else if (na == 0 || nb == 0) {
            for (size_t i = 0; i < na; ++i) {
                ops.push_back({'-', uint32_t(prefix + i + 1), 0});
            }
            for (size_t j = 0; j < nb; ++j) {
                ops.push_back({'+', 0, uint32_t(prefix + j + 1)});
            }
        } else {
            const size_t width = nb + 1;
            std::vector<uint32_t> dp((na + 1) * width, 0);
            for (size_t i = na; i-- > 0;) {
                for (size_t j = nb; j-- > 0;) {
                    if (a[prefix + i] == b[prefix + j]) {
                        dp[i * width + j] = 1 + dp[(i + 1) * width + (j + 1)];
                    } else {
                        dp[i * width + j] =
                            std::max(dp[(i + 1) * width + j], dp[i * width + (j + 1)]);
                    }
                }
            }
            size_t i = 0;
            size_t j = 0;
            while (i < na && j < nb) {
                if (a[prefix + i] == b[prefix + j]) {
                    ops.push_back({'=', uint32_t(prefix + i + 1),
                                   uint32_t(prefix + j + 1)});
                    ++i;
                    ++j;
                } else if (dp[(i + 1) * width + j] >= dp[i * width + (j + 1)]) {
                    ops.push_back({'-', uint32_t(prefix + i + 1), 0});
                    ++i;
                } else {
                    ops.push_back({'+', 0, uint32_t(prefix + j + 1)});
                    ++j;
                }
            }
            while (i < na) {
                ops.push_back({'-', uint32_t(prefix + i + 1), 0});
                ++i;
            }
            while (j < nb) {
                ops.push_back({'+', 0, uint32_t(prefix + j + 1)});
                ++j;
            }
        }
    }
    for (size_t k = 0; k < suffix; ++k) {
        const size_t ai = a.size() - suffix + k;
        const size_t bi = b.size() - suffix + k;
        ops.push_back({'=', uint32_t(ai + 1), uint32_t(bi + 1)});
    }
    return ops;
}

std::vector<CodeDiffHunk> hunks_from_ops(const std::vector<DiffOp>& ops,
                                         const std::vector<std::string>& a,
                                         const std::vector<std::string>& b,
                                         uint32_t context_lines) {
    std::vector<CodeDiffHunk> hunks;
    std::vector<size_t> changes;
    for (size_t i = 0; i < ops.size(); ++i) {
        if (ops[i].kind != '=') changes.push_back(i);
    }
    if (changes.empty()) return hunks;
    std::vector<std::pair<size_t, size_t>> groups;
    size_t group_first = changes[0];
    size_t group_last = changes[0];
    const size_t ctx = context_lines;
    for (size_t k = 1; k < changes.size(); ++k) {
        const size_t gap = changes[k] > group_last ? changes[k] - group_last - 1 : 0;
        if (gap <= ctx * 2) {
            group_last = changes[k];
        } else {
            groups.push_back({group_first, group_last});
            group_first = changes[k];
            group_last = changes[k];
        }
    }
    groups.push_back({group_first, group_last});
    std::vector<uint32_t> old_before(ops.size() + 1, 0);
    std::vector<uint32_t> new_before(ops.size() + 1, 0);
    for (size_t i = 0; i < ops.size(); ++i) {
        old_before[i + 1] = old_before[i] + (ops[i].kind != '+' ? 1u : 0u);
        new_before[i + 1] = new_before[i] + (ops[i].kind != '-' ? 1u : 0u);
    }
    for (const auto& [first, last] : groups) {
        const size_t s = first > ctx ? first - ctx : 0;
        const size_t e = std::min(ops.size(), last + ctx + 1);
        CodeDiffHunk hunk;
        hunk.old_count = old_before[e] - old_before[s];
        hunk.new_count = new_before[e] - new_before[s];
        hunk.old_start = hunk.old_count > 0 ? old_before[s] + 1 : old_before[s];
        hunk.new_start = hunk.new_count > 0 ? new_before[s] + 1 : new_before[s];
        for (size_t i = s; i < e; ++i) {
            const DiffOp& op = ops[i];
            CodeDiffLine line;
            if (op.kind == '=') {
                line.kind = DiffLineKind::Context;
                line.old_line = op.old_line;
                line.new_line = op.new_line;
                line.text = a[op.old_line - 1];
            } else if (op.kind == '-') {
                line.kind = DiffLineKind::Removed;
                line.old_line = op.old_line;
                line.text = a[op.old_line - 1];
            } else {
                line.kind = DiffLineKind::Added;
                line.new_line = op.new_line;
                line.text = b[op.new_line - 1];
            }
            hunk.lines.push_back(std::move(line));
        }
        hunks.push_back(std::move(hunk));
    }
    return hunks;
}

std::string trim_copy(std::string_view value) {
    while (!value.empty() && (value.front() == ' ' || value.front() == '\t' ||
                              value.front() == '\r' || value.front() == '\n')) {
        value.remove_prefix(1);
    }
    while (!value.empty() && (value.back() == ' ' || value.back() == '\t' ||
                              value.back() == '\r' || value.back() == '\n')) {
        value.remove_suffix(1);
    }
    return std::string(value);
}

bool starts_with(std::string_view value, std::string_view prefix) {
    return value.size() >= prefix.size() && value.substr(0, prefix.size()) == prefix;
}

std::string parse_range_path(std::string_view value, bool old_side) {
    value = std::string_view(value.data(), value.size());
    while (!value.empty() && (value.front() == ' ')) value.remove_prefix(1);
    const size_t tab = value.find('\t');
    if (tab != std::string_view::npos) value = value.substr(0, tab);
    while (!value.empty() && value.back() == '\r') value.remove_suffix(1);
    if (value.empty() || value == "/dev/null") return {};
    if (starts_with(value, "a/") || starts_with(value, "b/")) value.remove_prefix(2);
    (void)old_side;
    return std::string(value);
}

std::pair<std::string, std::string> split_git_paths(std::string_view rest) {
    // "a/path b/path"; prefer the separator before " b/" so spaces in the path
    // survive as far as possible.
    const size_t sep = rest.find(" b/");
    if (sep != std::string_view::npos) {
        std::string old_path(rest.substr(0, sep));
        std::string new_path(rest.substr(sep + 1));
        if (starts_with(old_path, "a/")) old_path.erase(0, 2);
        if (starts_with(new_path, "b/")) new_path.erase(0, 2);
        return {old_path, new_path};
    }
    std::string old_path;
    std::string new_path;
    size_t start = 0;
    std::vector<std::string> tokens;
    while (start < rest.size()) {
        size_t end = rest.find(' ', start);
        if (end == std::string_view::npos) end = rest.size();
        tokens.emplace_back(rest.substr(start, end - start));
        start = end + 1;
    }
    if (tokens.size() >= 2) {
        old_path = tokens[tokens.size() - 2];
        new_path = tokens[tokens.size() - 1];
    } else if (tokens.size() == 1) {
        new_path = tokens[0];
    }
    if (starts_with(old_path, "a/")) old_path.erase(0, 2);
    if (starts_with(new_path, "b/")) new_path.erase(0, 2);
    return {old_path, new_path};
}

bool parse_u32_field(std::string_view text, size_t& pos, uint32_t& value) {
    while (pos < text.size() && text[pos] == ' ') ++pos;
    size_t start = pos;
    uint64_t acc = 0;
    while (pos < text.size() && text[pos] >= '0' && text[pos] <= '9') {
        acc = acc * 10 + uint64_t(text[pos] - '0');
        if (acc > 0xFFFFFFFFull) acc = 0xFFFFFFFFull;
        ++pos;
    }
    if (pos == start) return false;
    value = uint32_t(acc);
    return true;
}

bool parse_hunk_header(std::string_view line, uint32_t& old_start, uint32_t& old_count,
                       uint32_t& new_start, uint32_t& new_count, std::string& section) {
    if (!starts_with(line, "@@ -")) return false;
    size_t pos = 4;
    uint32_t value = 0;
    if (!parse_u32_field(line, pos, value)) return false;
    old_start = value;
    old_count = 1;
    if (pos < line.size() && line[pos] == ',') {
        ++pos;
        if (!parse_u32_field(line, pos, value)) return false;
        old_count = value;
    }
    while (pos < line.size() && line[pos] == ' ') ++pos;
    if (pos >= line.size() || line[pos] != '+') return false;
    ++pos;
    if (!parse_u32_field(line, pos, value)) return false;
    new_start = value;
    new_count = 1;
    if (pos < line.size() && line[pos] == ',') {
        ++pos;
        if (!parse_u32_field(line, pos, value)) return false;
        new_count = value;
    }
    const size_t close = line.find("@@", pos);
    if (close == std::string_view::npos) return false;
    section = trim_copy(line.substr(close + 2));
    return true;
}

CodeDiffFile finalize_patch_file(CodeDiffFile file, const std::string& old_path,
                                 const std::string& new_path) {
    if (file.status == DiffFileStatus::Renamed || file.status == DiffFileStatus::Copied) {
        file.old_path = old_path;
        file.path = new_path.empty() ? old_path : new_path;
    } else if (file.status == DiffFileStatus::Added) {
        file.old_path.clear();
        if (!new_path.empty()) file.path = new_path;
    } else if (file.status == DiffFileStatus::Deleted) {
        file.old_path.clear();
        if (!old_path.empty()) file.path = old_path;
    } else if (file.status == DiffFileStatus::Modified) {
        if (old_path.empty() && !new_path.empty()) file.status = DiffFileStatus::Added;
        else if (!old_path.empty() && new_path.empty()) file.status = DiffFileStatus::Deleted;
        file.old_path.clear();
        if (!new_path.empty()) file.path = new_path;
        else if (!old_path.empty()) file.path = old_path;
    }
    if (file.path.empty()) file.path = new_path.empty() ? old_path : new_path;
    prepare_file(file);
    return file;
}

} // namespace

std::vector<std::string> split_lines(std::string_view text) {
    std::vector<std::string> out;
    if (text.empty()) return out;
    size_t start = 0;
    while (start < text.size()) {
        const size_t nl = text.find('\n', start);
        if (nl == std::string_view::npos) {
            std::string line(text.substr(start));
            if (!line.empty() && line.back() == '\r') line.pop_back();
            out.push_back(std::move(line));
            break;
        }
        std::string line(text.substr(start, nl - start));
        if (!line.empty() && line.back() == '\r') line.pop_back();
        out.push_back(std::move(line));
        start = nl + 1;
    }
    return out;
}

std::vector<SplitHunkRow> split_hunk(const CodeDiffHunk& hunk) {
    std::vector<SplitHunkRow> rows;
    const size_t count = hunk.lines.size();
    size_t i = 0;
    while (i < count) {
        if (hunk.lines[i].kind == DiffLineKind::Context) {
            rows.push_back({SplitHunkRow::Kind::Context, uint32_t(i), uint32_t(i)});
            ++i;
            continue;
        }
        std::vector<uint32_t> removed;
        std::vector<uint32_t> added;
        while (i < count && hunk.lines[i].kind != DiffLineKind::Context) {
            if (hunk.lines[i].kind == DiffLineKind::Removed) removed.push_back(uint32_t(i));
            else added.push_back(uint32_t(i));
            ++i;
        }
        const std::vector<SplitRef> paired = pair_block(removed, added, hunk);
        for (const SplitRef& ref : paired) {
            if (ref.old_index != UINT32_MAX && ref.new_index != UINT32_MAX) {
                rows.push_back({SplitHunkRow::Kind::Pair, ref.old_index, ref.new_index});
            } else if (ref.old_index != UINT32_MAX) {
                rows.push_back({SplitHunkRow::Kind::Removed, ref.old_index, UINT32_MAX});
            } else {
                rows.push_back({SplitHunkRow::Kind::Added, UINT32_MAX, ref.new_index});
            }
        }
    }
    return rows;
}

void prepare_file_impl(CodeDiffFile& file) {
    file.additions = 0;
    file.deletions = 0;
    for (CodeDiffHunk& hunk : file.hunks) {
        for (CodeDiffLine& line : hunk.lines) {
            line.changes.clear();
            if (line.kind == DiffLineKind::Added) ++file.additions;
            else if (line.kind == DiffLineKind::Removed) ++file.deletions;
        }
        const std::vector<SplitHunkRow> rows = split_hunk(hunk);
        for (const SplitHunkRow& row : rows) {
            if (row.kind != SplitHunkRow::Kind::Pair) continue;
            if (row.old_index >= hunk.lines.size() || row.new_index >= hunk.lines.size()) {
                continue;
            }
            std::vector<std::pair<uint32_t, uint32_t>> old_changes;
            std::vector<std::pair<uint32_t, uint32_t>> new_changes;
            word_changes(hunk.lines[row.old_index].text, hunk.lines[row.new_index].text,
                         old_changes, new_changes);
            hunk.lines[row.old_index].changes = std::move(old_changes);
            hunk.lines[row.new_index].changes = std::move(new_changes);
        }
    }
}

void prepare_file(CodeDiffFile& file) { prepare_file_impl(file); }

CodeDiffFile build_file_from_texts(const std::string& path, std::string_view before,
                                   std::string_view after, uint32_t context_lines) {
    CodeDiffFile file;
    file.path = path;
    file.old_text = std::string(before);
    file.new_text = std::string(after);
    if (before.empty() && !after.empty()) file.status = DiffFileStatus::Added;
    else if (!before.empty() && after.empty()) file.status = DiffFileStatus::Deleted;
    else file.status = DiffFileStatus::Modified;
    const std::vector<std::string> a = split_lines(before);
    const std::vector<std::string> b = split_lines(after);
    const std::vector<DiffOp> ops = diff_ops(a, b);
    file.hunks = hunks_from_ops(ops, a, b, context_lines);
    prepare_file_impl(file);
    return file;
}

std::vector<CodeDiffFile> parse_patch(std::string_view patch) {
    std::vector<CodeDiffFile> files;
    bool has_file = false;
    CodeDiffFile current;
    std::string old_path;
    std::string new_path;
    bool in_hunk = false;
    CodeDiffHunk* hunk = nullptr;
    uint32_t cur_old = 1;
    uint32_t cur_new = 1;

    auto flush = [&]() {
        if (!has_file) return;
        const bool meaningful = !current.hunks.empty() || !old_path.empty() ||
                                !new_path.empty() || current.binary ||
                                !current.path.empty();
        if (meaningful) {
            files.push_back(finalize_patch_file(std::move(current), old_path, new_path));
        }
        current = CodeDiffFile{};
        old_path.clear();
        new_path.clear();
        in_hunk = false;
        hunk = nullptr;
        has_file = false;
    };
    auto ensure_file = [&]() -> CodeDiffFile& {
        if (!has_file) {
            has_file = true;
            current = CodeDiffFile{};
        }
        return current;
    };

    size_t pos = 0;
    while (pos <= patch.size()) {
        size_t end = patch.find('\n', pos);
        const bool last = end == std::string_view::npos;
        if (last) end = patch.size();
        std::string_view line = patch.substr(pos, end - pos);
        if (!line.empty() && line.back() == '\r') line.remove_suffix(1);
        if (last && line.empty() && pos == patch.size()) break;

        if (starts_with(line, "diff --git ")) {
            flush();
            ensure_file();
            auto [p_old, p_new] = split_git_paths(line.substr(11));
            old_path = p_old;
            new_path = p_new;
            current.path = p_new;
            in_hunk = false;
            hunk = nullptr;
        } else if (starts_with(line, "new file mode ")) {
            ensure_file().status = DiffFileStatus::Added;
        } else if (starts_with(line, "deleted file mode ")) {
            ensure_file().status = DiffFileStatus::Deleted;
        } else if (starts_with(line, "rename from ")) {
            old_path = trim_copy(line.substr(12));
            auto& f = ensure_file();
            f.status = DiffFileStatus::Renamed;
            f.old_path = old_path;
        } else if (starts_with(line, "rename to ")) {
            new_path = trim_copy(line.substr(10));
            auto& f = ensure_file();
            f.status = DiffFileStatus::Renamed;
            f.path = new_path;
        } else if (starts_with(line, "copy from ")) {
            old_path = trim_copy(line.substr(10));
            ensure_file().status = DiffFileStatus::Copied;
        } else if (starts_with(line, "copy to ")) {
            new_path = trim_copy(line.substr(8));
            ensure_file().status = DiffFileStatus::Copied;
        } else if (!in_hunk && starts_with(line, "--- ")) {
            auto& f = ensure_file();
            old_path = parse_range_path(line.substr(4), true);
            if (!old_path.empty()) f.path = old_path;
            hunk = nullptr;
        } else if (!in_hunk && starts_with(line, "+++ ")) {
            auto& f = ensure_file();
            new_path = parse_range_path(line.substr(4), false);
            if (!new_path.empty()) f.path = new_path;
            hunk = nullptr;
        } else if (!in_hunk &&
                   (starts_with(line, "Binary files ") || starts_with(line, "GIT binary patch"))) {
            ensure_file().binary = true;
        } else if (starts_with(line, "@@ -")) {
            auto& f = ensure_file();
            uint32_t os = 0, oc = 0, ns = 0, nc = 0;
            std::string section;
            if (parse_hunk_header(line, os, oc, ns, nc, section)) {
                CodeDiffHunk nh;
                nh.old_start = os;
                nh.old_count = oc;
                nh.new_start = ns;
                nh.new_count = nc;
                nh.section = std::move(section);
                f.hunks.push_back(std::move(nh));
                hunk = &f.hunks.back();
                in_hunk = true;
                cur_old = oc > 0 ? os : os + 1;
                cur_new = nc > 0 ? ns : ns + 1;
            }
        } else if (in_hunk && hunk && !line.empty() && line[0] == '\\') {
            if (!hunk->lines.empty()) hunk->lines.back().no_newline = true;
        } else if (in_hunk && hunk) {
            if (line.empty()) {
                CodeDiffLine l;
                l.kind = DiffLineKind::Context;
                l.old_line = cur_old++;
                l.new_line = cur_new++;
                l.text.clear();
                hunk->lines.push_back(std::move(l));
            } else if (line[0] == ' ' || line[0] == '-' || line[0] == '+') {
                CodeDiffLine l;
                l.text = std::string(line.substr(1));
                if (line[0] == ' ') {
                    l.kind = DiffLineKind::Context;
                    l.old_line = cur_old++;
                    l.new_line = cur_new++;
                } else if (line[0] == '-') {
                    l.kind = DiffLineKind::Removed;
                    l.old_line = cur_old++;
                } else {
                    l.kind = DiffLineKind::Added;
                    l.new_line = cur_new++;
                }
                hunk->lines.push_back(std::move(l));
            }
        }
        if (last) break;
        pos = end + 1;
    }
    flush();
    return files;
}

} // namespace bamboo::code_editor::logic::diff
