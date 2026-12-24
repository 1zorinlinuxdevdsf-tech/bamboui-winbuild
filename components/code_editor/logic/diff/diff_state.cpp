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

#include "diff_state.hpp"

#include <algorithm>
#include <cmath>
#include <limits>

namespace bamboo::code_editor::logic {

namespace {

uint32_t count_digits(uint32_t value) {
    uint32_t digits = 1;
    while (value >= 10) {
        value /= 10;
        ++digits;
    }
    return digits;
}

uint32_t display_columns(std::string_view text) {
    uint32_t cols = 0;
    for (size_t i = 0; i < text.size(); ++i) {
        const unsigned char c = static_cast<unsigned char>(text[i]);
        if (c == '\t') {
            cols = (cols / 4 + 1) * 4;
        } else if ((c & 0xC0) != 0x80) {
            ++cols;
        }
    }
    return cols;
}

std::string join_lines(const std::vector<std::string>& lines) {
    size_t total = lines.size() > 1 ? lines.size() - 1 : 0;
    for (const std::string& line : lines) total += line.size();
    std::string out;
    out.reserve(total);
    for (size_t i = 0; i < lines.size(); ++i) {
        if (i > 0) out.push_back('\n');
        out += lines[i];
    }
    return out;
}

void configure_side(DiffState::SideSyntax& side, const std::string& text, bool has_source,
                    const SyntaxProvider* provider, const std::string& lang) {
    side.captures.clear();
    side.multiline.clear();
    side.ready = true;
    if (!has_source || !provider || lang.empty() || lang == "none") return;
    side.buffer.set_text(text);
    side.engine.set_provider(provider, lang);
    if (!side.engine.has_parser() || !side.engine.has_highlights()) return;
    side.engine.on_buffer_changed(side.buffer);
    if (!text.empty()) side.captures = side.engine.highlights_in(0, side.buffer.size());
    std::sort(side.captures.begin(), side.captures.end(),
              [](const auto& a, const auto& b) {
                  if (a.start != b.start) return a.start < b.start;
                  return a.end < b.end;
              });
    for (const auto& span : side.captures) {
        if (span.end <= span.start) continue;
        const uint32_t l0 = side.buffer.line_of_offset(span.start);
        const uint32_t l1 = side.buffer.line_of_offset(span.end - 1);
        if (l1 > l0) side.multiline.push_back(span);
    }
}

} // namespace

void DiffState::set_document(CodeDiff doc) {
    document = std::move(doc);
    files.clear();
    for (CodeDiffFile& file : document.files) {
        diff::prepare_file(file);
        files.emplace_back();
        FileState& fs = files.back();
        fs.file = std::move(file);
        fs.old_lines = diff::split_lines(fs.file.old_text);
        fs.new_lines = diff::split_lines(fs.file.new_text);
        fs.has_old_source = !fs.file.old_text.empty();
        fs.has_new_source = !fs.file.new_text.empty();
        fs.additions = fs.file.additions;
        fs.deletions = fs.file.deletions;

        uint32_t max_number = 0;
        if (fs.has_old_source) max_number = std::max(max_number, uint32_t(fs.old_lines.size()));
        if (fs.has_new_source) max_number = std::max(max_number, uint32_t(fs.new_lines.size()));
        for (const CodeDiffHunk& hunk : fs.file.hunks) {
            for (const CodeDiffLine& line : hunk.lines) {
                if (line.old_line) max_number = std::max(max_number, *line.old_line);
                if (line.new_line) max_number = std::max(max_number, *line.new_line);
            }
        }
        fs.digits = std::max<uint32_t>(3, count_digits(max_number));

        uint32_t max_cols = 0;
        if (!fs.old_lines.empty() || !fs.new_lines.empty()) {
            for (const std::string& line : fs.old_lines) max_cols = std::max(max_cols, display_columns(line));
            for (const std::string& line : fs.new_lines) max_cols = std::max(max_cols, display_columns(line));
        } else {
            for (const CodeDiffHunk& hunk : fs.file.hunks) {
                for (const CodeDiffLine& line : hunk.lines) {
                    max_cols = std::max(max_cols, display_columns(line.text));
                }
            }
        }
        fs.max_columns = max_cols;

        // Unchanged ranges between hunks. Line numbers are 1-based; a hunk
        // with zero lines on a side starts after its header start value.
        fs.gaps.clear();
        fs.gaps.reserve(fs.file.hunks.size() + 1);
        uint32_t prev_old = 1;
        uint32_t prev_new = 1;
        for (const CodeDiffHunk& hunk : fs.file.hunks) {
            const uint32_t first_old = hunk.old_count > 0 ? hunk.old_start : hunk.old_start + 1;
            const uint32_t first_new = hunk.new_count > 0 ? hunk.new_start : hunk.new_start + 1;
            Gap gap;
            gap.old_start = prev_old;
            gap.new_start = prev_new;
            const uint32_t old_len = first_old > prev_old ? first_old - prev_old : 0;
            const uint32_t new_len = first_new > prev_new ? first_new - prev_new : 0;
            if (fs.has_old_source && fs.has_new_source) {
                gap.len = std::min(old_len, new_len);
            } else {
                gap.len = old_len;
            }
            gap.has_len = true;
            fs.gaps.push_back(gap);
            prev_old = first_old + hunk.old_count;
            prev_new = first_new + hunk.new_count;
        }
        Gap tail;
        tail.old_start = prev_old;
        tail.new_start = prev_new;
        if (fs.has_old_source && fs.has_new_source) {
            const uint32_t rem_old =
                fs.old_lines.size() + 1 > prev_old
                    ? uint32_t(fs.old_lines.size() + 1 - prev_old)
                    : 0;
            const uint32_t rem_new =
                fs.new_lines.size() + 1 > prev_new
                    ? uint32_t(fs.new_lines.size() + 1 - prev_new)
                    : 0;
            tail.len = std::min(rem_old, rem_new);
            tail.has_len = true;
        } else if (fs.has_old_source) {
            tail.len = fs.old_lines.size() + 1 > prev_old
                           ? uint32_t(fs.old_lines.size() + 1 - prev_old)
                           : 0;
            tail.has_len = true;
        } else {
            tail.len = 0;
            tail.has_len = false;
        }
        fs.gaps.push_back(tail);
        fs.revealed.assign(fs.gaps.size(), Reveal{});
    }
    document.files.clear();
    mode = DiffViewMode::Unified;
    selected_row = -1;
    selected_side = 1;
    dirty_rows = true;
    rebuild_rows();
}

void DiffState::set_mode(DiffViewMode next) {
    if (mode == next) return;
    mode = next;
    dirty_rows = true;
    rebuild_rows();
}

void DiffState::prepare(const SyntaxProvider* provider, const std::string& lang, float line_h) {
    if (line_h > 0.0f && std::fabs(line_height - line_h) > 0.05f) {
        line_height = line_h;
        header_height = std::max(36.0f, line_height * 2.2f);
        gap_height = std::max(28.0f, line_height * 1.6f);
        note_height = std::max(34.0f, line_height * 2.0f);
        dirty_rows = true;
    }
    for (FileState& fs : files) {
        const std::string lang_id = !fs.file.syntax.empty() ? fs.file.syntax : lang;
        if (!fs.syntax_configured || fs.syntax_provider != provider ||
            fs.syntax_lang != lang_id) {
            fs.syntax_provider = provider;
            fs.syntax_lang = lang_id;
            fs.syntax_configured = true;
            configure_side(fs.old_syntax,
                           fs.has_old_source ? join_lines(fs.old_lines) : std::string(),
                           fs.has_old_source, provider, lang_id);
            configure_side(fs.new_syntax,
                           fs.has_new_source ? join_lines(fs.new_lines) : std::string(),
                           fs.has_new_source, provider, lang_id);
        }
    }
    if (dirty_rows) rebuild_rows();
}

bool DiffState::expandable(uint32_t file_index) const {
    if (file_index >= files.size()) return false;
    const FileState& fs = files[file_index];
    return fs.has_old_source && fs.has_new_source;
}

bool DiffState::hidden(uint32_t file_index, uint32_t gap_index, uint32_t* out) const {
    if (file_index >= files.size()) return false;
    const FileState& fs = files[file_index];
    if (gap_index >= fs.gaps.size() || gap_index >= fs.revealed.size()) return false;
    const Gap& gap = fs.gaps[gap_index];
    if (!gap.has_len) {
        if (out) *out = 0;
        return false;
    }
    const Reveal& rv = fs.revealed[gap_index];
    const uint32_t top = std::min(rv.top, gap.len);
    const uint32_t bottom = std::min(rv.bottom, gap.len - top);
    if (out) *out = gap.len - top - bottom;
    return true;
}

void DiffState::expand(uint32_t file_index, uint32_t gap_index, Expand how) {
    if (!expandable(file_index)) return;
    FileState& fs = files[file_index];
    if (gap_index >= fs.gaps.size() || gap_index >= fs.revealed.size()) return;
    const Gap& gap = fs.gaps[gap_index];
    if (!gap.has_len) return;
    Reveal& rv = fs.revealed[gap_index];
    const uint32_t top = std::min(rv.top, gap.len);
    const uint32_t bottom = std::min(rv.bottom, gap.len - top);
    const uint32_t hidden_count = gap.len - top - bottom;
    if (hidden_count == 0) return;
    constexpr uint32_t kStep = 20;
    const bool last = gap_index >= fs.file.hunks.size();
    switch (how) {
        case Expand::All:
            rv.top = top + hidden_count;
            break;
        case Expand::Down:
            rv.top = top + std::min(hidden_count, kStep);
            break;
        case Expand::Up:
            if (last) rv.top = top + std::min(hidden_count, kStep);
            else rv.bottom = bottom + std::min(hidden_count, kStep);
            break;
    }
    dirty_rows = true;
    rebuild_rows();
}

void DiffState::expand_ends(uint32_t file_index, uint32_t gap_index) {
    if (!expandable(file_index)) return;
    FileState& fs = files[file_index];
    if (gap_index >= fs.gaps.size() || gap_index >= fs.revealed.size()) return;
    const Gap& gap = fs.gaps[gap_index];
    if (!gap.has_len) return;
    Reveal& rv = fs.revealed[gap_index];
    const uint32_t top = std::min(rv.top, gap.len);
    const uint32_t bottom = std::min(rv.bottom, gap.len - top);
    const uint32_t hidden_count = gap.len - top - bottom;
    if (hidden_count == 0) return;
    constexpr uint32_t kStep = 20;
    uint32_t taken = 0;
    if (hidden_count <= kStep) {
        rv.top = top + hidden_count;
        taken = hidden_count;
    } else {
        const uint32_t first = std::min(kStep, hidden_count);
        rv.top = top + first;
        taken += first;
        const uint32_t remaining = hidden_count - taken;
        rv.bottom = bottom + std::min(kStep, remaining);
    }
    (void)taken;
    dirty_rows = true;
    rebuild_rows();
}

void DiffState::rebuild_rows() {
    dirty_rows = false;
    rows.clear();
    selected_row = -1;
    header_height = std::max(36.0f, line_height * 2.2f);
    gap_height = std::max(28.0f, line_height * 1.6f);
    note_height = std::max(34.0f, line_height * 2.0f);
    auto push = [&](Row row) {
        float h = line_height;
        switch (row.kind) {
            case RowKind::FileHeader: h = header_height; break;
            case RowKind::Note: h = note_height; break;
            case RowKind::Gap: h = gap_height; break;
            default: h = line_height; break;
        }
        row.height = h;
        rows.push_back(row);
    };
    for (uint32_t f = 0; f < files.size(); ++f) {
        FileState& fs = files[f];
        if (files.size() > 1) {
            Row header;
            header.kind = RowKind::FileHeader;
            header.file = f;
            push(header);
        }
        if (fs.file.hunks.empty()) {
            Row note;
            note.kind = RowKind::Note;
            note.file = f;
            push(note);
            continue;
        }
        for (uint32_t gi = 0; gi <= fs.file.hunks.size(); ++gi) {
            const Gap& gap = fs.gaps[gi];
            const Reveal& rv = fs.revealed[gi];
            const uint32_t len = gap.has_len ? gap.len : 0;
            const uint32_t top = std::min(rv.top, len);
            const uint32_t bottom = std::min(rv.bottom, len - top);
            for (uint32_t k = 0; k < top; ++k) {
                Row r;
                r.kind = RowKind::Context;
                r.file = f;
                r.old_line = gap.old_start + k;
                r.new_line = gap.new_start + k;
                push(r);
            }
            const uint32_t hidden_count = len - top - bottom;
            if (hidden_count > 0) {
                Row r;
                r.kind = RowKind::Gap;
                r.file = f;
                r.gap = gi;
                push(r);
            }
            for (uint32_t k = len - bottom; k < len; ++k) {
                Row r;
                r.kind = RowKind::Context;
                r.file = f;
                r.old_line = gap.old_start + k;
                r.new_line = gap.new_start + k;
                push(r);
            }
            if (gi >= fs.file.hunks.size()) continue;
            const CodeDiffHunk& hunk = fs.file.hunks[gi];
            if (mode == DiffViewMode::Unified) {
                for (uint32_t li = 0; li < hunk.lines.size(); ++li) {
                    Row r;
                    r.kind = RowKind::Line;
                    r.file = f;
                    r.hunk = gi;
                    r.line = li;
                    push(r);
                }
            } else {
                const std::vector<diff::SplitHunkRow> split = diff::split_hunk(hunk);
                for (const diff::SplitHunkRow& sr : split) {
                    Row r;
                    r.file = f;
                    r.hunk = gi;
                    if (sr.kind == diff::SplitHunkRow::Kind::Pair) {
                        r.kind = RowKind::Pair;
                        r.old_line = sr.old_index;
                        r.new_line = sr.new_index;
                    } else {
                        r.kind = RowKind::Line;
                        r.line = sr.kind == diff::SplitHunkRow::Kind::Context
                                     ? sr.old_index
                                     : (sr.kind == diff::SplitHunkRow::Kind::Removed
                                            ? sr.old_index
                                            : sr.new_index);
                    }
                    push(r);
                }
            }
        }
    }
    row_tops.assign(rows.size() + 1, 0.0f);
    for (size_t i = 0; i < rows.size(); ++i) {
        row_tops[i + 1] = row_tops[i] + rows[i].height;
    }
}

void DiffState::select_row(int row_index, int side) {
    if (row_index < 0 || row_index >= int(rows.size())) {
        clear_selection();
        return;
    }
    const RowKind kind = rows[size_t(row_index)].kind;
    if (kind != RowKind::Line && kind != RowKind::Context && kind != RowKind::Pair) {
        clear_selection();
        return;
    }
    selected_row = row_index;
    selected_side = side == 0 ? 0 : 1;
}

void DiffState::clear_selection() {
    selected_row = -1;
    selected_side = 1;
}

int DiffState::sole_side(uint32_t file_index) const {
    if (file_index >= files.size()) return -1;
    const CodeDiffFile& file = files[file_index].file;
    if (file.status == DiffFileStatus::Added) return 1;
    if (file.status == DiffFileStatus::Deleted) return 0;
    return -1;
}

DiffState::Cell DiffState::cell(uint32_t row_index, int side) const {
    Cell out;
    if (row_index >= rows.size()) return out;
    const Row& row = rows[row_index];
    if (row.file >= files.size()) return out;
    const FileState& fs = files[row.file];
    side = side == 0 ? 0 : 1;
    if (row.kind == RowKind::Context) {
        out.present = true;
        out.kind = DiffLineKind::Context;
        const uint32_t number = side == 0 ? row.old_line : row.new_line;
        out.number = number;
        out.source_line = number;
        const std::vector<std::string>& lines = side == 0 ? fs.old_lines : fs.new_lines;
        if (number >= 1 && size_t(number) <= lines.size()) {
            out.text = &lines[size_t(number - 1)];
        } else {
            const std::vector<std::string>& other = side == 0 ? fs.new_lines : fs.old_lines;
            const uint32_t other_num = side == 0 ? row.new_line : row.old_line;
            if (other_num >= 1 && size_t(other_num) <= other.size()) {
                out.text = &other[size_t(other_num - 1)];
            }
        }
        return out;
    }
    if (row.kind == RowKind::Line) {
        if (row.hunk >= fs.file.hunks.size()) return out;
        const CodeDiffHunk& hunk = fs.file.hunks[row.hunk];
        if (row.line >= hunk.lines.size()) return out;
        const CodeDiffLine& line = hunk.lines[row.line];
        if (line.kind == DiffLineKind::Context) {
            out.present = true;
            out.kind = DiffLineKind::Context;
            const uint32_t number =
                side == 0 ? line.old_line.value_or(0) : line.new_line.value_or(0);
            out.number = number;
            out.source_line = number;
            out.text = &line.text;
            out.no_newline = line.no_newline;
            return out;
        }
        if (line.kind == DiffLineKind::Removed && side != 0) return out;
        if (line.kind == DiffLineKind::Added && side != 1) return out;
        out.present = true;
        out.kind = line.kind;
        out.number = side == 0 ? line.old_line.value_or(0) : line.new_line.value_or(0);
        out.source_line = out.number;
        out.text = &line.text;
        out.changes = &line.changes;
        out.no_newline = line.no_newline;
        return out;
    }
    if (row.kind == RowKind::Pair) {
        if (row.hunk >= fs.file.hunks.size()) return out;
        const CodeDiffHunk& hunk = fs.file.hunks[row.hunk];
        const uint32_t index = side == 0 ? row.old_line : row.new_line;
        if (index >= hunk.lines.size()) return out;
        const CodeDiffLine& line = hunk.lines[index];
        out.present = true;
        out.kind = line.kind;
        out.number = side == 0 ? line.old_line.value_or(0) : line.new_line.value_or(0);
        out.source_line = out.number;
        out.text = &line.text;
        out.changes = &line.changes;
        out.no_newline = line.no_newline;
    }
    return out;
}

std::string DiffState::selected_text() const {
    if (selected_row < 0 || selected_row >= int(rows.size())) return {};
    Cell c = cell(uint32_t(selected_row), selected_side);
    if (!c.present) c = cell(uint32_t(selected_row), 1 - selected_side);
    if (!c.present || !c.text) return {};
    return *c.text;
}

} // namespace bamboo::code_editor::logic
