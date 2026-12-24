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

#include <bamboo/core/frame.hpp>
#include <bamboo/ime/ImeConfig.hpp>
#include <bamboo/ime/ImeTypes.hpp>

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace bamboo::ime {

// ── UTF-8 helpers (byte offsets are the public currency) ────────────────────
uint32_t utf8_prev_byte(std::string_view text, uint32_t at);
uint32_t utf8_next_byte(std::string_view text, uint32_t at);
uint32_t utf8_char_count(std::string_view text);
uint32_t utf8_byte_to_char(std::string_view text, uint32_t byte_offset);
uint32_t utf8_char_to_byte(std::string_view text, uint32_t char_offset);
void append_utf8(std::string& out, uint32_t codepoint);

// ── Undo/redo with coalescing ────────────────────────────────────────────────
struct ImeEditSnapshot {
    std::string text{};
    uint32_t caret = 0;
    uint32_t anchor = 0;
};

class ImeEditHistory {
public:
    // Records the state BEFORE an edit. Consecutive pushes with the same
    // non-empty `coalesce_key` merge into the earlier snapshot (one undo step
    // for a run). An empty key always creates a separate step.
    void push(const ImeEditSnapshot& before, std::string_view coalesce_key = {});
    bool undo(ImeEditSnapshot& current_io);
    bool redo(ImeEditSnapshot& current_io);
    void seal() { m_last_key.clear(); }
    void clear();
    [[nodiscard]] bool can_undo() const { return !m_undo.empty(); }
    [[nodiscard]] bool can_redo() const { return !m_redo.empty(); }
    [[nodiscard]] size_t undo_size() const { return m_undo.size(); }

private:
    std::vector<ImeEditSnapshot> m_undo{};
    std::vector<ImeEditSnapshot> m_redo{};
    std::string m_last_key{};
};

// ── Editable field model shared by the host and tests ────────────────────────
struct ImeEditableState {
    std::string text{};
    uint32_t caret = 0;
    uint32_t anchor = 0; // selection anchor; == caret when no selection
    bool multiline = true;
    bool overwrite = false;
    ImeEditHistory history{};
    ImePreedit preedit{};
    bool has_preedit = false;

    [[nodiscard]] bool has_selection() const { return anchor != caret; }
    [[nodiscard]] uint32_t selection_start() const {
        return anchor < caret ? anchor : caret;
    }
    [[nodiscard]] uint32_t selection_end() const {
        return anchor < caret ? caret : anchor;
    }
};

// Applies a preedit update (stores it in the editable state).
void ime_editable_apply_preedit(ImeEditableState& state, const ImePreedit& preedit);
void ime_editable_clear_preedit(ImeEditableState& state);

// Commits text at the caret, replacing an active selection. Single-line fields
// turn newlines/tabs into spaces. Overwrite mode replaces the next codepoint
// when there is no selection. Records an undo snapshot (coalescing when
// `coalesce_key` is non-empty) and updates caret/anchor.
bool ime_editable_commit(ImeEditableState& state, std::string_view text,
                         bool coalesce = false, std::string_view coalesce_key = "ime");

// Deletes `n_chars` Unicode characters starting `offset_chars` from the caret
// (negative = before the caret), IBus DeleteSurroundingText semantics.
bool ime_editable_delete_surrounding(ImeEditableState& state, int offset_chars,
                                     int n_chars);

ImeSurroundingText ime_editable_surrounding(const ImeEditableState& state,
                                            int max_chars = defaults::kMaxSurroundingChars);

bool ime_editable_undo(ImeEditableState& state);
bool ime_editable_redo(ImeEditableState& state);

// Mirrors the editable state into a Frame node: committed text, caret and the
// inline preedit overlay fields consumed by the text renderer. `underline`
// comes from ImeConfig::preedit; colors are resolved from Theme tokens.
void ime_editable_apply_node(const ImeEditableState& state, Node& node,
                             bool preedit_visible = true, bool underline = true);

// Standalone node preedit helpers for surfaces/tests.
void ime_apply_node_preedit(Node& node, const ImePreedit& preedit, bool underline = true);
void ime_clear_node_preedit(Node& node);

} // namespace bamboo::ime
