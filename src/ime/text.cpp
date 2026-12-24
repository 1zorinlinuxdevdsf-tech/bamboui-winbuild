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

#include <bamboo/ime/ImeText.hpp>

#include <algorithm>
#include <cstdio>

namespace bamboo::ime {

uint32_t utf8_prev_byte(std::string_view text, uint32_t at) {
    if (at == 0) return 0;
    if (at > text.size()) at = uint32_t(text.size());
    uint32_t i = at - 1;
    while (i > 0 && (static_cast<unsigned char>(text[i]) & 0xC0u) == 0x80u) --i;
    return i;
}

uint32_t utf8_next_byte(std::string_view text, uint32_t at) {
    if (at >= text.size()) return uint32_t(text.size());
    uint32_t i = at + 1;
    while (i < text.size() &&
           (static_cast<unsigned char>(text[i]) & 0xC0u) == 0x80u) {
        ++i;
    }
    return i;
}

uint32_t utf8_char_count(std::string_view text) {
    uint32_t count = 0;
    for (char c : text) {
        if ((static_cast<unsigned char>(c) & 0xC0u) != 0x80u) ++count;
    }
    return count;
}

uint32_t utf8_byte_to_char(std::string_view text, uint32_t byte_offset) {
    byte_offset = std::min(byte_offset, uint32_t(text.size()));
    uint32_t count = 0;
    for (uint32_t i = 0; i < byte_offset; ++i) {
        if ((static_cast<unsigned char>(text[i]) & 0xC0u) != 0x80u) ++count;
    }
    return count;
}

uint32_t utf8_char_to_byte(std::string_view text, uint32_t char_offset) {
    uint32_t seen = 0;
    uint32_t i = 0;
    while (i < text.size()) {
        if ((static_cast<unsigned char>(text[i]) & 0xC0u) != 0x80u) {
            if (seen == char_offset) return i;
            ++seen;
        }
        ++i;
    }
    return uint32_t(text.size());
}

void append_utf8(std::string& out, uint32_t codepoint) {
    if (codepoint <= 0x7F) {
        out.push_back(char(codepoint));
    } else if (codepoint <= 0x7FF) {
        out.push_back(char(0xC0 | (codepoint >> 6)));
        out.push_back(char(0x80 | (codepoint & 0x3F)));
    } else if (codepoint <= 0xFFFF) {
        out.push_back(char(0xE0 | (codepoint >> 12)));
        out.push_back(char(0x80 | ((codepoint >> 6) & 0x3F)));
        out.push_back(char(0x80 | (codepoint & 0x3F)));
    } else if (codepoint <= 0x10FFFF) {
        out.push_back(char(0xF0 | (codepoint >> 18)));
        out.push_back(char(0x80 | ((codepoint >> 12) & 0x3F)));
        out.push_back(char(0x80 | ((codepoint >> 6) & 0x3F)));
        out.push_back(char(0x80 | (codepoint & 0x3F)));
    }
}

void ImeEditHistory::push(const ImeEditSnapshot& before, std::string_view coalesce_key) {
    m_redo.clear();
    if (!coalesce_key.empty() && !m_last_key.empty() && m_last_key == coalesce_key &&
        !m_undo.empty()) {
        // Merge into the previous step: keep the older "before" snapshot.
        return;
    }
    m_undo.push_back(before);
    m_last_key.assign(coalesce_key);
}

bool ImeEditHistory::undo(ImeEditSnapshot& current_io) {
    if (m_undo.empty()) return false;
    ImeEditSnapshot previous = std::move(m_undo.back());
    m_undo.pop_back();
    m_redo.push_back(std::move(current_io));
    current_io = std::move(previous);
    m_last_key.clear();
    return true;
}

bool ImeEditHistory::redo(ImeEditSnapshot& current_io) {
    if (m_redo.empty()) return false;
    ImeEditSnapshot next = std::move(m_redo.back());
    m_redo.pop_back();
    m_undo.push_back(std::move(current_io));
    current_io = std::move(next);
    m_last_key.clear();
    return true;
}

void ImeEditHistory::clear() {
    m_undo.clear();
    m_redo.clear();
    m_last_key.clear();
}

void ime_editable_apply_preedit(ImeEditableState& state, const ImePreedit& preedit) {
    state.preedit = preedit;
    state.has_preedit = !preedit.empty();
    if (preedit.cursor > preedit.text.size()) {
        state.preedit.cursor = uint32_t(preedit.text.size());
    }
}

void ime_editable_clear_preedit(ImeEditableState& state) {
    state.preedit = ImePreedit{};
    state.has_preedit = false;
}

static ImeEditSnapshot snapshot_of(const ImeEditableState& state) {
    return ImeEditSnapshot{state.text, state.caret, state.anchor};
}

static void restore_snapshot(ImeEditableState& state, const ImeEditSnapshot& snap) {
    state.text = snap.text;
    state.caret = std::min(snap.caret, uint32_t(state.text.size()));
    state.anchor = std::min(snap.anchor, uint32_t(state.text.size()));
}

bool ime_editable_commit(ImeEditableState& state, std::string_view text, bool coalesce,
                         std::string_view coalesce_key) {
    if (text.empty()) return false;
    std::string insert;
    insert.reserve(text.size());
    for (char c : text) {
        if (!state.multiline && (c == '\n' || c == '\r' || c == '\t')) {
            insert.push_back(' ');
        } else if (c != '\r') {
            insert.push_back(c);
        }
    }
    if (insert.empty()) return false;

    const uint32_t caret = std::min(state.caret, uint32_t(state.text.size()));
    const uint32_t start = std::min(state.selection_start(), uint32_t(state.text.size()));
    const uint32_t end = std::min(state.selection_end(), uint32_t(state.text.size()));
    state.history.push(snapshot_of(state), coalesce ? coalesce_key : std::string_view{});

    if (end > start) {
        state.text.erase(start, end - start);
        state.caret = start;
    }
    if (state.overwrite && start == end && state.caret < state.text.size()) {
        const uint32_t next = utf8_next_byte(state.text, state.caret);
        state.text.erase(state.caret, next - state.caret);
    }
    state.text.insert(state.caret, insert);
    state.caret += uint32_t(insert.size());
    state.anchor = state.caret;
    ime_editable_clear_preedit(state);
    (void)caret;
    return true;
}

bool ime_editable_delete_surrounding(ImeEditableState& state, int offset_chars,
                                     int n_chars) {
    if (n_chars <= 0) return false;
    const uint32_t caret = std::min(state.caret, uint32_t(state.text.size()));
    const int caret_chars = int(utf8_byte_to_char(state.text, caret));
    const int total_chars = int(utf8_char_count(state.text));
    int begin_char = caret_chars + offset_chars;
    if (begin_char < 0) begin_char = 0;
    int end_char = begin_char + n_chars;
    if (end_char > total_chars) end_char = total_chars;
    if (end_char <= begin_char) return false;
    const uint32_t begin_byte = utf8_char_to_byte(state.text, uint32_t(begin_char));
    const uint32_t end_byte = utf8_char_to_byte(state.text, uint32_t(end_char));
    if (end_byte <= begin_byte) return false;

    state.history.push(snapshot_of(state), {});
    state.text.erase(begin_byte, end_byte - begin_byte);
    const uint32_t removed = end_byte - begin_byte;
    if (state.caret > end_byte) state.caret -= removed;
    else if (state.caret >= begin_byte) state.caret = begin_byte;
    if (state.anchor > end_byte) state.anchor -= removed;
    else if (state.anchor >= begin_byte) state.anchor = begin_byte;
    return true;
}

ImeSurroundingText ime_editable_surrounding(const ImeEditableState& state, int max_chars) {
    ImeSurroundingText out;
    uint32_t cursor = std::min(state.caret, uint32_t(state.text.size()));
    uint32_t anchor = std::min(state.anchor, uint32_t(state.text.size()));
    std::string text = state.text;
    uint32_t base = 0;
    if (max_chars > 0) {
        const uint32_t total = utf8_char_count(text);
        if (int(total) > max_chars) {
            const uint32_t caret_char = utf8_byte_to_char(text, cursor);
            int start_char = int(caret_char) - max_chars / 2;
            if (start_char < 0) start_char = 0;
            int end_char = start_char + max_chars;
            if (end_char > int(total)) {
                end_char = int(total);
                start_char = std::max(0, end_char - max_chars);
            }
            base = utf8_char_to_byte(text, uint32_t(start_char));
            const uint32_t end_byte = utf8_char_to_byte(text, uint32_t(end_char));
            text = text.substr(base, end_byte - base);
            cursor = std::min(cursor, end_byte) > base ? std::min(cursor, end_byte) - base : 0;
            anchor = std::min(anchor, end_byte) > base ? std::min(anchor, end_byte) - base : 0;
        }
    }
    out.text = std::move(text);
    out.cursor = cursor;
    out.anchor = anchor;
    return out;
}

bool ime_editable_undo(ImeEditableState& state) {
    ImeEditSnapshot current = snapshot_of(state);
    if (!state.history.undo(current)) return false;
    restore_snapshot(state, current);
    ime_editable_clear_preedit(state);
    return true;
}

bool ime_editable_redo(ImeEditableState& state) {
    ImeEditSnapshot current = snapshot_of(state);
    if (!state.history.redo(current)) return false;
    restore_snapshot(state, current);
    ime_editable_clear_preedit(state);
    return true;
}

void ime_apply_node_preedit(Node& node, const ImePreedit& preedit, bool underline) {
    if (preedit.text.empty() || !preedit.visible) {
        ime_clear_node_preedit(node);
        return;
    }
    NodeImeState& ims = ensure_node_ime(node);
    ims.preedit_text = preedit.text;
    ims.preedit_cursor = std::min(preedit.cursor, uint32_t(preedit.text.size()));
    ims.preedit_has_selection = preedit.has_selection;
    ims.preedit_selection_start =
        std::min(preedit.selection_start, uint32_t(preedit.text.size()));
    ims.preedit_selection_end =
        std::min(preedit.selection_end, uint32_t(preedit.text.size()));
    ims.preedit_visible = true;
    ims.preedit_underline = underline;
}

void ime_clear_node_preedit(Node& node) {
    if (!node.ime_state) return;
    NodeImeState& ims = *node.ime_state;
    ims.preedit_text.clear();
    ims.preedit_cursor = 0;
    ims.preedit_has_selection = false;
    ims.preedit_selection_start = 0;
    ims.preedit_selection_end = 0;
    ims.preedit_visible = false;
    ims.preedit_underline = false;
}

void ime_editable_apply_node(const ImeEditableState& state, Node& node,
                             bool preedit_visible, bool underline) {
    node.text = state.text;
    node.caret = std::min(state.caret, uint32_t(state.text.size()));
    if (state.has_preedit && preedit_visible) {
        ime_apply_node_preedit(node, state.preedit, underline);
    } else {
        ime_clear_node_preedit(node);
    }
}

} // namespace bamboo::ime
