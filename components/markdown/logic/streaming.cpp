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

// Streaming repair, the incremental Stream and incremental edit reparse.
// Stable top-level blocks are never mutated by a tail append; when the
// previous snapshot is still referenced a new Document is produced, while the
// common single-owner path reuses the existing block vector without copying
// the stable prefix (no O(n^2) deep copies).

#include "MarkdownLogic.hpp"

#include <bamboo/components/markdown/MarkdownApi.hpp>

#include "../syntax/syntax_internal.hpp"

#include <algorithm>
#include <map>
#include <set>

namespace bamboo::markdown {

namespace {

std::string_view trim_view(std::string_view s) {
    while (!s.empty() && (s.front() == ' ' || s.front() == '\t' || s.front() == '\r')) s.remove_prefix(1);
    while (!s.empty() && (s.back() == ' ' || s.back() == '\t' || s.back() == '\r')) s.remove_suffix(1);
    return s;
}

bool line_has_equal_or_quotes(std::string_view line) {
    line = trim_view(line);
    return line.find(':') != std::string_view::npos ||
           (!line.empty() && (line[0] == '-' || line[0] == '#' || line[0] == '['));
}

struct FenceScanState {
    char ch = 0;
    int len = 0;
};

FenceScanState scan_fence_line(std::string_view raw, FenceScanState state) {
    size_t i = 0;
    int cols = 0;
    while (i < raw.size() && (raw[i] == ' ' || raw[i] == '\t')) {
        if (raw[i] == '\t') cols += 4 - (cols % 4);
        else ++cols;
        ++i;
    }
    if (cols >= 4) return state;
    const std::string_view t = raw.substr(i);
    if (state.ch == 0) {
        if (t.empty() || (t[0] != '`' && t[0] != '~')) return state;
        int n = 0;
        while (n < int(t.size()) && t[size_t(n)] == t[0]) ++n;
        if (n < 3) return state;
        const std::string_view info = trim_view(t.substr(size_t(n)));
        if (t[0] == '`' && info.find('`') != std::string_view::npos) return state;
        return {t[0], n};
    }
    int n = 0;
    while (n < int(t.size()) && t[size_t(n)] == state.ch) ++n;
    if (n >= state.len && trim_view(t.substr(size_t(n))).empty()) return {};
    return state;
}

bool frontmatter_close_line(std::string_view trimmed, bool toml) {
    if (toml) return trimmed == "+++";
    return trimmed == "---" || trimmed == "...";
}

} // namespace

namespace detail {

bool frontmatter_open_at_start(std::string_view source) {
    if (!source.empty() && static_cast<unsigned char>(source[0]) == 0xEF &&
        source.size() >= 3 && static_cast<unsigned char>(source[1]) == 0xBB &&
        static_cast<unsigned char>(source[2]) == 0xBF) {
        source.remove_prefix(3);
    }
    size_t line_end = source.find('\n');
    if (line_end == std::string_view::npos) line_end = source.size();
    std::string_view first = trim_view(source.substr(0, line_end));
    bool toml = false;
    if (first == "---") toml = false;
    else if (first == "+++") toml = true;
    else return false;
    size_t pos = line_end == source.size() ? source.size() : line_end + 1;
    bool content = false;
    bool looks = false;
    while (pos <= source.size()) {
        size_t e = source.find('\n', pos);
        if (e == std::string_view::npos) e = source.size();
        const std::string_view raw = source.substr(pos, e - pos);
        const std::string_view t = trim_view(raw);
        if (frontmatter_close_line(t, toml)) return false;
        if (!t.empty()) {
            content = true;
            if (line_has_equal_or_quotes(raw)) looks = true;
        }
        if (e == source.size()) break;
        pos = e + 1;
    }
    (void)content;
    // If content is present, only treat it as frontmatter when it looks like
    // YAML/TOML (a colon/assignment or list/comment); otherwise a leading
    // thematic break must not swallow a whole streamed document.
    if (!looks) {
        // Opening line alone with no content yet: keep the stream open until
        // the next line disambiguates.
        size_t after = line_end == source.size() ? source.size() : line_end + 1;
        return after >= source.size();
    }
    return true;
}

void remap_tail_ids(std::vector<Block>& tail, const std::vector<Block>& prefix) {
    std::map<std::string, int, std::less<>> seen;
    std::function<void(const std::vector<Block>&)> collect_headings =
        [&](const std::vector<Block>& blocks) {
            for (const Block& b : blocks) {
                if (b.kind == BlockKind::Heading && !b.id.empty()) seen[b.id]++;
                collect_headings(b.children);
            }
        };
    collect_headings(prefix);
    std::function<bool(const Block&)> is_generated = [](const Block& b) {
        const std::string base = slug(plain_text(b.inlines));
        if (b.id == base) return true;
        if (b.id.size() > base.size() + 1 && b.id.compare(0, base.size(), base) == 0 &&
            b.id[base.size()] == '-') {
            for (size_t i = base.size() + 1; i < b.id.size(); ++i) {
                if (b.id[i] < '0' || b.id[i] > '9') return false;
            }
            return true;
        }
        return false;
    };
    std::function<void(std::vector<Block>&)> fix = [&](std::vector<Block>& blocks) {
        for (Block& b : blocks) {
            if (b.kind == BlockKind::Heading) {
                if (b.id.empty() || is_generated(b)) {
                    std::string id = slug(plain_text(b.inlines));
                    if (id.empty()) id = "section";
                    const int n = seen[id]++;
                    if (n > 0) id += "-" + std::to_string(n);
                    b.id = std::move(id);
                } else {
                    seen[b.id]++;
                }
            }
            fix(b.children);
        }
    };
    fix(tail);
}

} // namespace detail

std::string repair_stream(std::string_view source) {
    std::string out(source);
    // Open frontmatter at byte 0: close it so the partial document already
    // renders as a properties block while the stream is in flight.
    {
        std::string_view view = source;
        if (view.size() >= 3 && static_cast<unsigned char>(view[0]) == 0xEF &&
            static_cast<unsigned char>(view[1]) == 0xBB &&
            static_cast<unsigned char>(view[2]) == 0xBF) {
            view.remove_prefix(3);
        }
        size_t e = view.find('\n');
        if (e == std::string_view::npos) e = view.size();
        const std::string_view first = trim_view(view.substr(0, e));
        if (first == "---" || first == "+++") {
            const bool toml = first == "+++";
            size_t pos = e == view.size() ? view.size() : e + 1;
            bool closed = false;
            bool looks = false;
            while (pos <= view.size()) {
                size_t le = view.find('\n', pos);
                if (le == std::string_view::npos) le = view.size();
                const std::string_view raw = view.substr(pos, le - pos);
                const std::string_view t = trim_view(raw);
                if (frontmatter_close_line(t, toml)) {
                    closed = true;
                    break;
                }
                if (!t.empty() && line_has_equal_or_quotes(raw)) looks = true;
                if (le == view.size()) break;
                pos = le + 1;
            }
            if (!closed && looks) {
                out += "\n";
                out += toml ? "+++" : "---";
                return out;
            }
        }
    }

    // Scan fences first. An open fence runs to EOF and needs no inline repair.
    FenceScanState fence;
    size_t last_para = 0;
    size_t scan_pos = 0;
    while (scan_pos <= out.size()) {
        size_t e = out.find('\n', scan_pos);
        if (e == std::string::npos) e = out.size();
        const std::string_view line = std::string_view(out).substr(scan_pos, e - scan_pos);
        if (trim_view(line).empty()) last_para = e;
        fence = scan_fence_line(line, fence);
        if (e == out.size()) break;
        scan_pos = e + 1;
    }
    if (fence.ch != 0) return out;

    // A marker just opened after whitespace has no content to wrap: drop it
    // instead of closing an empty "****".
    size_t end = out.size();
    while (end > last_para &&
           (out[end - 1] == '*' || out[end - 1] == '_' || out[end - 1] == '~' ||
            out[end - 1] == '=' || out[end - 1] == '`' || out[end - 1] == '$')) {
        --end;
    }
    if (end < out.size() && (end == 0 || out[end - 1] == ' ' || out[end - 1] == '\n')) {
        out.resize(end);
    }

    const size_t tail_start = std::min(last_para, out.size());
    // Scan the tail with a marker stack so unclosed constructs are closed in
    // reverse opening order (e.g. "**bold `code" -> "**bold `code`**"), while
    // ignoring markers inside open code/math spans and closed fences.
    std::vector<std::string> closers;
    int code_run = 0;
    int math_run = 0;
    bool in_code = false;
    bool in_math = false;
    FenceScanState tail_fence;
    size_t pos = tail_start;
    bool in_fence = false;
    while (pos < out.size()) {
        size_t e = out.find('\n', pos);
        if (e == std::string::npos) e = out.size();
        const std::string_view line = std::string_view(out).substr(pos, e - pos);
        const FenceScanState next_fence = scan_fence_line(line, tail_fence);
        if (tail_fence.ch == 0 && next_fence.ch != 0) {
            tail_fence = next_fence;
            in_fence = true;
        } else if (tail_fence.ch != 0 && next_fence.ch == 0) {
            tail_fence = next_fence;
            in_fence = false;
            pos = e == out.size() ? out.size() + 1 : e + 1;
            continue;
        } else {
            tail_fence = next_fence;
        }
        if (in_fence) {
            pos = e == out.size() ? out.size() + 1 : e + 1;
            continue;
        }
        for (size_t i = 0; i < line.size();) {
            const char c = line[i];
            if (c == '\\') {
                i += 2;
                continue;
            }
            if (in_code) {
                if (c == '`') {
                    int run = 0;
                    while (i + run < line.size() && line[i + run] == '`') ++run;
                    if (run == code_run) {
                        in_code = false;
                        code_run = 0;
                        if (!closers.empty() && closers.back()[0] == '`') closers.pop_back();
                    }
                    i += size_t(run);
                    continue;
                }
                ++i;
                continue;
            }
            if (in_math) {
                if (c == '$') {
                    int run = 0;
                    while (i + run < line.size() && line[i + run] == '$') ++run;
                    if (run == math_run) {
                        in_math = false;
                        math_run = 0;
                        if (!closers.empty() && closers.back()[0] == '$') closers.pop_back();
                    }
                    i += size_t(run);
                    continue;
                }
                ++i;
                continue;
            }
            if (c == '`') {
                int run = 0;
                while (i + run < line.size() && line[i + run] == '`') ++run;
                in_code = true;
                code_run = run;
                closers.emplace_back(size_t(run), '`');
                i += size_t(run);
                continue;
            }
            if (c == '$') {
                int run = 0;
                while (i + run < line.size() && line[i + run] == '$') ++run;
                in_math = true;
                math_run = run;
                closers.emplace_back(size_t(run), '$');
                i += size_t(run);
                continue;
            }
            if (c == '*' || c == '_' || c == '~' || c == '=') {
                int run = 0;
                while (i + run < line.size() && line[i + run] == c) ++run;
                const char prev = i == 0 ? '\n' : line[i - 1];
                const char next = i + size_t(run) < line.size() ? line[i + size_t(run)] : '\n';
                const bool ws_prev = prev == ' ' || prev == '\t' || prev == '\n';
                const bool ws_next = next == ' ' || next == '\t' || next == '\n';
                const bool prev_punct = (prev >= '!' && prev <= '/') || (prev >= ':' && prev <= '@') ||
                                        (prev >= '[' && prev <= '`') || (prev >= '{' && prev <= '~');
                const bool next_punct = (next >= '!' && next <= '/') || (next >= ':' && next <= '@') ||
                                        (next >= '[' && next <= '`') || (next >= '{' && next <= '~');
                const bool left = !ws_next && (!next_punct || ws_prev || prev_punct);
                const bool right = !ws_prev && (!prev_punct || ws_next || next_punct);
                bool can_open = left;
                bool can_close = right;
                if (c == '_') {
                    can_open = left && (!right || prev_punct);
                    can_close = right && (!left || next_punct);
                }
                if (!can_open && !can_close) {
                    i += size_t(run);
                    continue;
                }
                if (c == '*' || c == '_') {
                    const std::string single(1, c);
                    const std::string pair(2, c);
                    int n = run;
                    while (n > 0) {
                        bool popped = false;
                        if (can_close && !closers.empty()) {
                            if (closers.back() == single) {
                                closers.pop_back();
                                --n;
                                popped = true;
                            } else if (n >= 2 && closers.back() == pair) {
                                closers.pop_back();
                                n -= 2;
                                popped = true;
                            }
                        }
                        if (popped) continue;
                        if (!can_open) break;
                        if (n >= 2) {
                            closers.push_back(pair);
                            n -= 2;
                        } else {
                            closers.push_back(single);
                            --n;
                        }
                    }
                } else if ((c == '~' || c == '=') && run == 2) {
                    const std::string marker(2, c);
                    if (can_close && !closers.empty() && closers.back() == marker) {
                        closers.pop_back();
                    } else if (can_open) {
                        closers.push_back(marker);
                    }
                }
                i += size_t(run);
                continue;
            }
            ++i;
        }
        pos = e == out.size() ? out.size() + 1 : e + 1;
    }
    // Link tail on the last line: "[label](url" needs a closing ')'.
    const size_t last_nl = out.rfind('\n');
    const size_t line_start = last_nl == std::string_view::npos ? 0 : last_nl + 1;
    const std::string_view last_line = std::string_view(out).substr(line_start);
    const size_t open = last_line.rfind("](");
    if (open != std::string_view::npos) {
        const bool closed = last_line.find(')', open) != std::string_view::npos;
        const bool has_tick = last_line.substr(open).find('`') != std::string_view::npos;
        if (!closed && !has_tick) out += ")";
    }
    for (auto it = closers.rbegin(); it != closers.rend(); ++it) out += *it;
    return out;
}

Stream::Stream(Options options) : m_options(options), m_doc(std::make_shared<Document>()) {}

void Stream::reset(std::string_view source) {
    m_source.assign(source);
    m_stable_blocks = 0;
    m_tail_begin = 0;
    m_open_frontmatter = false;
    m_doc = std::make_shared<Document>();
    reparse_tail();
}

void Stream::append(std::string_view chunk) {
    m_source.append(chunk);
    reparse_tail();
}

void Stream::reparse_tail() {
    const bool open_frontmatter = detail::frontmatter_open_at_start(m_source);
    const bool has_frontmatter_at_zero =
        !m_source.empty() &&
        (m_source.rfind("---", 0) == 0 || m_source.rfind("+++", 0) == 0 ||
         (m_source.size() >= 3 && static_cast<unsigned char>(m_source[0]) == 0xEF &&
          m_source.find("---", 3) == 3));
    const bool global = open_frontmatter || m_source.find("[^") != std::string::npos ||
                        m_source.find("]:") != std::string::npos ||
                        m_source.find("^[") != std::string::npos;
    const std::string repaired = repair_stream(m_source);

    if (global || m_stable_blocks == 0 || !m_doc) {
        m_doc = std::make_shared<Document>(parse(repaired, m_options));
        if (has_frontmatter_at_zero && m_open_frontmatter && !open_frontmatter) {
            // Frontmatter just closed: full reparse already happened.
        }
        m_open_frontmatter = open_frontmatter;
    } else {
        const size_t tail_begin = std::min<size_t>(m_tail_begin, repaired.size());
        Options tail_options = m_options;
        if (tail_begin > 0) tail_options.frontmatter = false;
        Document tail = parse(std::string_view(repaired).substr(tail_begin), tail_options);
        detail::shift_ranges(tail.blocks, uint32_t(tail_begin));
        const size_t stable = std::min(m_stable_blocks, m_doc->blocks.size());
        std::vector<Block> prefix(m_doc->blocks.begin(), m_doc->blocks.begin() + long(stable));
        detail::remap_tail_ids(tail.blocks, prefix);
        if (m_doc.use_count() == 1) {
            // Single owner: mutate the existing block vector in place; stable
            // blocks are untouched and no deep copy is made.
            m_doc->blocks.resize(stable);
            for (Block& b : tail.blocks) m_doc->blocks.push_back(std::move(b));
            // Keep references/properties from the stable prefix; tail has
            // none because global definitions force a full parse.
        } else {
            auto fresh = std::make_shared<Document>();
            fresh->properties = m_doc->properties;
            fresh->property_info = m_doc->property_info;
            fresh->references = m_doc->references;
            fresh->footnotes = m_doc->footnotes;
            fresh->blocks.assign(m_doc->blocks.begin(), m_doc->blocks.begin() + long(stable));
            for (Block& b : tail.blocks) fresh->blocks.push_back(std::move(b));
            m_doc = std::move(fresh);
        }
        m_open_frontmatter = false;
    }

    if (m_doc->blocks.size() >= 2) {
        m_stable_blocks = m_doc->blocks.size() - 1;
        m_tail_begin = m_doc->blocks.back().range.begin;
    } else {
        m_stable_blocks = 0;
        m_tail_begin = 0;
    }
    if (m_open_frontmatter) {
        m_stable_blocks = 0;
        m_tail_begin = 0;
    }
}

bool apply_edit(std::string& source, const Edit& edit) {
    if (edit.begin > edit.end || edit.end > source.size()) return false;
    source.replace(edit.begin, edit.end - edit.begin, edit.text);
    return true;
}

bool apply_transaction(std::string& source, const EditTransaction& transaction) {
    std::vector<Edit> edits = transaction.edits;
    std::sort(edits.begin(), edits.end(), [](const Edit& a, const Edit& b) {
        if (a.begin != b.begin) return a.begin < b.begin;
        return a.end < b.end;
    });
    uint32_t previous_end = 0;
    bool first = true;
    for (const Edit& e : edits) {
        if (e.begin > e.end || e.end > source.size()) return false;
        if (!first && e.begin < previous_end) return false;
        previous_end = e.end;
        first = false;
    }
    for (auto it = edits.rbegin(); it != edits.rend(); ++it) {
        source.replace(it->begin, it->end - it->begin, it->text);
    }
    return true;
}

Edit delete_block_edit(const Block& block) {
    Edit e;
    e.begin = block.range.begin;
    e.end = block.range.end;
    return e;
}

Edit split_block_edit(const Block& block, uint32_t at, std::string_view separator) {
    Edit e;
    e.begin = std::clamp(at, block.range.begin, block.range.end);
    e.end = e.begin;
    e.text = std::string(separator);
    return e;
}

Document reparse(const Document& previous, std::string_view source, const Edit& edit) {
    if (source.size() > 0 && edit.begin <= edit.end) {
        // Global constructs (frontmatter, footnotes, reference definitions)
        // can affect blocks anywhere, so reparse the whole document.
        const bool frontmatter_affected =
            !previous.blocks.empty() && previous.blocks.front().kind == BlockKind::Frontmatter &&
            edit.begin <= previous.blocks.front().range.end;
        const bool global = frontmatter_affected ||
                            source.find("[^") != std::string_view::npos ||
                            source.find("]:") != std::string_view::npos ||
                            source.find("^[") != std::string_view::npos ||
                            (source.size() >= 3 && source.rfind("---", 0) == 0) ||
                            source.rfind("+++", 0) == 0;
        if (!global) {
            size_t keep = 0;
            for (size_t i = 0; i < previous.blocks.size(); ++i) {
                if (previous.blocks[i].range.end <= edit.begin &&
                    !(previous.blocks[i].kind == BlockKind::Frontmatter &&
                      edit.begin < previous.blocks[i].range.end)) {
                    keep = i + 1;
                } else {
                    break;
                }
            }
            size_t cut = 0;
            if (keep < previous.blocks.size()) cut = previous.blocks[keep].range.begin;
            else if (!previous.blocks.empty()) cut = previous.blocks.back().range.end;
            if (cut <= source.size()) {
                Document doc;
                doc.options = previous.options;
                for (size_t i = 0; i < keep; ++i) doc.blocks.push_back(previous.blocks[i]);
                doc.properties = previous.properties;
                doc.property_info = previous.property_info;
                doc.references = previous.references;
                Options tail_options = previous.options;
                if (cut > 0) tail_options.frontmatter = false;
                Document tail = parse(source.substr(cut), tail_options);
                detail::shift_ranges(tail.blocks, uint32_t(cut));
                std::vector<Block> prefix = doc.blocks;
                detail::remap_tail_ids(tail.blocks, prefix);
                for (Block& b : tail.blocks) doc.blocks.push_back(std::move(b));
                if (!doc.blocks.empty() && doc.blocks.front().kind == BlockKind::Frontmatter &&
                    doc.properties.empty()) {
                    // Preserve frontmatter properties copied above.
                }
                return doc;
            }
        }
    }
    return parse(source);
}

} // namespace bamboo::markdown
