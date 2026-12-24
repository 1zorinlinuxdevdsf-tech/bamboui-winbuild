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

#include "../buffer/buffer.hpp"
#include "../selection/selection.hpp"

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace bamboo::code_editor::logic {

// One auto-pairing rule: typing `open` also inserts `close` after the caret
// (caret stays between), typing the closer when it is already the next text
// skips over it, and Backspace between the pair removes both. Symmetric
// rules (open == close, quotes) never pair right after a word character, so
// apostrophes in words stay plain.
struct AutopairRule {
    std::string open;
    std::string close;
};

struct AutopairDecision {
    enum class Kind { Insert, SkipClose };
    Kind kind = Kind::Insert;
    // Insert: full text to insert at the selection (typed char + closer);
    // caret_after is its byte offset from the insertion start.
    std::string text;
    uint32_t caret_after = 0;
    // SkipClose: existing closer is already ahead; advance over it without
    // inserting the typed character.
    uint32_t skip_bytes = 0;
};

// The built-in rule table lives in registry.hpp (one folder per pair
// type: brackets/, quotes/, angle/, comment/). Hosts replace or extend
// it per editor through the public API (set/add/clear_editor_autopair*).

// Byte spans of a pair straddling the caret (open before, close after),
// for pair Backspace and Enter expansion. Tag pairs report real spans.
struct PairSpan {
    uint32_t open_len = 0;
    uint32_t close_len = 0;
};

// Stateful per-editor engine: rules + enabled flag. Input commands ask it
// what a keystroke should become; the engine itself never touches the
// buffer, so it stays unit-testable like the decorations.
class AutopairEngine {
public:
    AutopairEngine();

    [[nodiscard]] bool enabled() const { return enabled_; }
    void set_enabled(bool on) {
        enabled_ = on;
        touched_ = true;
    }
    // Markup tag completion is a language capability, not a static rule:
    // only HTML/XML/Vue/Svelte/TSX enable it. C++/Rust generics stay plain.
    [[nodiscard]] bool tag_pairs() const { return tag_pairs_; }
    void set_tag_pairs(bool on) { tag_pairs_ = on; }
    [[nodiscard]] const std::vector<AutopairRule>& rules() const { return rules_; }
    void set_rules(std::vector<AutopairRule> rules) {
        rules_ = std::move(rules);
        touched_ = true;
    }
    void add_rule(AutopairRule rule);
    void clear_rules() {
        rules_.clear();
        touched_ = true;
    }
    // True once host code changed anything through the API (props seeding
    // in ui::build only applies CodeEditorProps::auto_pair until then).
    [[nodiscard]] bool user_touched() const { return touched_; }

    // What typing `typed` (one encoded codepoint) at the caret should do,
    // or nullopt for a plain insertion. Selections with a range never pair.
    [[nodiscard]] std::optional<AutopairDecision> on_typed_char(
        EditorBuffer& buffer, const Selection& selection, std::string_view typed) const;

    // The pair span straddling the caret (static rule or dynamic tag), for
    // pair Backspace and Enter expansion, or nullopt.
    [[nodiscard]] std::optional<PairSpan> pair_around(EditorBuffer& buffer,
                                                    const Selection& selection) const;

private:
    std::vector<AutopairRule> rules_;
    bool enabled_ = true;
    bool tag_pairs_ = false;
    bool touched_ = false;
};

} // namespace bamboo::code_editor::logic