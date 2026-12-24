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

#include "editor_state.hpp"

#include <algorithm>
#include <array>
#include <unordered_map>

namespace bamboo::code_editor::logic {

namespace {

std::unordered_map<std::string, std::unique_ptr<EditorState>>& registry() {
    static std::unordered_map<std::string, std::unique_ptr<EditorState>> states;
    return states;
}

// Signals live apart from the state registry: bindings may still point at a
// closed editor's cell until the next rebuild, so closing a tab must not leave
// dangling pointers. Reopening the same name reuses the same cell.
std::unordered_map<std::string, std::unique_ptr<Signal<EditorCursorPosition>>>&
cursor_signal_registry() {
    static std::unordered_map<std::string, std::unique_ptr<Signal<EditorCursorPosition>>>
        signals;
    return signals;
}

float& default_zoom_store() {
    static float value = 1.0f;
    return value;
}

constexpr int kModControlBit = 0x2; // kShortcutModControl

std::array<std::vector<EditorShortcutCombo>, 3>& shortcut_store() {
    static auto* store =
        new std::array<std::vector<EditorShortcutCombo>, 3>{{
            {{EditorShortcutCombo{61, kModControlBit},
              EditorShortcutCombo{334, kModControlBit},
              // GLFW reports key by US position: on latam layouts the '+'
              // key sits at the RightBracket position and arrives as 93.
              EditorShortcutCombo{93, kModControlBit}}}, // ZoomIn: Ctrl+= / Ctrl+KP_Add / Ctrl+RightBracket (latam '+')
            {{EditorShortcutCombo{45, kModControlBit},
              EditorShortcutCombo{333, kModControlBit},
              // Latam layouts report the '-' key (grave position) as Slash.
              EditorShortcutCombo{47, kModControlBit}}}, // ZoomOut: Ctrl+- / Ctrl+KP_Subtract / Ctrl+Slash (latam '-')
            {{EditorShortcutCombo{48, kModControlBit},
              EditorShortcutCombo{320, kModControlBit}}}, // ZoomReset: Ctrl+0 / Ctrl+KP_0
        }};
    return *store;
}

size_t shortcut_index(EditorShortcutAction action) {
    switch (action) {
        case EditorShortcutAction::ZoomIn: return 0;
        case EditorShortcutAction::ZoomOut: return 1;
        case EditorShortcutAction::ZoomReset: return 2;
    }
    return 0;
}

} // namespace

EditorState& editor_state_for(std::string_view name) {
    const std::string key(name);
    auto& states = registry();
    auto it = states.find(key);
    if (it == states.end()) {
        it = states.emplace(key, std::make_unique<EditorState>()).first;
        it->second->zoom = default_zoom_store();
    }
    return *it->second;
}

void erase_editor_state(std::string_view name) { registry().erase(std::string(name)); }

EditorCursorPosition compute_cursor_position(EditorState& state) {
    EditorCursorPosition pos;
    const uint32_t size = state.buffer.size();
    const uint32_t caret = std::min(state.selection.focus, size);
    pos.offset = caret;
    pos.line_index = state.buffer.line_of_offset(caret);
    pos.line = pos.line_index + 1;
    pos.column_bytes = state.buffer.column_of_offset(caret);
    // Display column: 1-based Unicode character index within the line (tabs
    // count as one character, like editor caret positions). column_bytes
    // keeps the exact byte coordinate used by syntax/underlines.
    const uint32_t line_start = state.buffer.line_start(pos.line_index);
    const std::string& text = state.buffer.text();
    const uint32_t end = std::min(caret, uint32_t(text.size()));
    uint32_t column = 1;
    for (uint32_t i = line_start; i < end; ++i) {
        const unsigned char c = static_cast<unsigned char>(text[i]);
        if ((c & 0xC0u) != 0x80u) ++column;
    }
    pos.column = column;
    pos.has_selection = state.selection.has_range();
    pos.selection_start = state.selection.start();
    pos.selection_end = state.selection.end();
    return pos;
}

Signal<EditorCursorPosition>& cursor_signal_for(std::string_view name) {
    const std::string key(name);
    auto& signals = cursor_signal_registry();
    auto it = signals.find(key);
    if (it == signals.end()) {
        it = signals
                 .emplace(key, std::make_unique<Signal<EditorCursorPosition>>())
                 .first;
    }
    return *it->second;
}

void publish_cursor_position(std::string_view name, EditorState& state) {
    cursor_signal_for(name).set(compute_cursor_position(state));
}

namespace {

std::string& default_editor_font_store() {
    static std::string value = "monospace";
    return value;
}

bool is_editor_font_sentinel(std::string_view family) {
    return family.empty() || family == "monospace";
}

} // namespace

void set_default_editor_font_family(std::string_view family) {
    default_editor_font_store() = family.empty() ? "monospace" : std::string(family);
}

std::string default_editor_font_family() { return default_editor_font_store(); }

float clamp_editor_zoom(float scale) {
    return std::clamp(scale, kEditorMinZoom, kEditorMaxZoom);
}

void set_default_editor_zoom(float scale) {
    default_zoom_store() = clamp_editor_zoom(scale);
}

float default_editor_zoom() { return default_zoom_store(); }

void set_editor_shortcuts(EditorShortcutAction action,
                          const std::vector<EditorShortcutCombo>& combos) {
    shortcut_store()[shortcut_index(action)] = combos;
}

void add_editor_shortcut(EditorShortcutAction action, EditorShortcutCombo combo) {
    shortcut_store()[shortcut_index(action)].push_back(combo);
}

void clear_editor_shortcuts(EditorShortcutAction action) {
    shortcut_store()[shortcut_index(action)].clear();
}

const std::vector<EditorShortcutCombo>& editor_shortcuts(
    EditorShortcutAction action) {
    return shortcut_store()[shortcut_index(action)];
}

bool shortcut_matches(const EditorShortcutCombo& combo, int key, int mods) {
    if (combo.key == 0 || combo.key != key) return false;
    return (mods & combo.mods) == combo.mods;
}

std::string resolve_editor_font_family(std::string_view props_family,
                                       const EditorState& state) {
    if (!state.font_family_override.empty()) return state.font_family_override;
    if (!is_editor_font_sentinel(props_family)) return std::string(props_family);
    const std::string& fallback = default_editor_font_store();
    return fallback.empty() ? "monospace" : fallback;
}

} // namespace bamboo::code_editor::logic
