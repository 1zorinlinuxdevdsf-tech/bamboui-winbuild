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

#include "autopairing.hpp"
#include "registry.hpp"
#include "tags/logic.hpp"

#include <algorithm>

namespace bamboo::code_editor::logic {

namespace {

bool ends_with_at(const std::string& text, uint32_t pos, std::string_view needle) {
    return pos >= needle.size() &&
           text.compare(pos - uint32_t(needle.size()), needle.size(), needle) == 0;
}

bool starts_with_at(const std::string& text, uint32_t pos, std::string_view needle) {
    return pos + needle.size() <= text.size() &&
           text.compare(pos, needle.size(), needle) == 0;
}

// True when (buffer[0..caret] + typed) ends with `needle`, without ever
// materializing the concatenated string.
bool completes(const std::string& text, uint32_t caret, std::string_view typed,
               std::string_view needle) {
    if (needle.size() < typed.size()) {
        // The needle is shorter than the typed char alone: the suffix of
        // (before + typed) is decided by typed alone.
        return typed.compare(typed.size() - needle.size(), needle.size(), needle) == 0;
    }
    if (needle.size() == typed.size()) return needle == typed;
    if (needle.substr(needle.size() - typed.size()) != typed) return false;
    return ends_with_at(text, caret, needle.substr(0, needle.size() - typed.size()));
}

bool is_word_byte(char c) {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
           (c >= '0' && c <= '9') || c == '_';
}

// Rule pointers sorted longest-first so multi-char rules (/*, <!--) win
// over their single-char prefixes.
std::vector<const AutopairRule*> longest_first(const std::vector<AutopairRule>& rules,
                                               bool by_open) {
    std::vector<const AutopairRule*> out;
    out.reserve(rules.size());
    for (const AutopairRule& rule : rules) out.push_back(&rule);
    std::sort(out.begin(), out.end(), [by_open](const AutopairRule* a, const AutopairRule* b) {
        const size_t la = by_open ? a->open.size() : a->close.size();
        const size_t lb = by_open ? b->open.size() : b->close.size();
        return la > lb;
    });
    return out;
}

} // namespace

AutopairEngine::AutopairEngine() : rules_(autopairing::default_autopair_rules()) {}

void AutopairEngine::add_rule(AutopairRule rule) {
    if (rule.open.empty() || rule.close.empty()) return;
    rules_.erase(std::remove_if(rules_.begin(), rules_.end(),
                                 [&](const AutopairRule& r) { return r.open == rule.open; }),
                  rules_.end());
    rules_.push_back(std::move(rule));
    touched_ = true;
}

std::optional<AutopairDecision> AutopairEngine::on_typed_char(
    EditorBuffer& buffer, const Selection& selection, std::string_view typed) const {
    if (!enabled_ || rules_.empty() || selection.has_range() || typed.empty())
        return std::nullopt;
    const std::string& text = buffer.text();
    const uint32_t caret = selection.caret();

    // Dynamic tags first: '>' after <name ...> closes the tag (tags/logic),
    // but only for languages whose config opts into tag pairs.
    if (tag_pairs_ && typed == ">") {
        if (auto decision = autopairing::tags::try_close_tag(buffer, selection)) return decision;
    }

    // Skip over an existing closer the typed char would complete.
    for (const AutopairRule* rule : longest_first(rules_, false)) {
        if (completes(text, caret, typed, rule->close) &&
            starts_with_at(text, caret, rule->close)) {
            AutopairDecision decision;
            decision.kind = AutopairDecision::Kind::SkipClose;
            decision.skip_bytes = uint32_t(rule->close.size());
            return decision;
        }
    }

    // Insert the closer after a just-completed opener.
    for (const AutopairRule* rule : longest_first(rules_, true)) {
        if (!completes(text, caret, typed, rule->open)) continue;
        // Apostrophes inside words (don't) stay plain: symmetric quote rules
        // never pair right after a word character.
        if (rule->open == rule->close && caret > 0 && is_word_byte(text[caret - 1]))
            continue;
        AutopairDecision decision;
        decision.kind = AutopairDecision::Kind::Insert;
        decision.text = std::string(typed) + rule->close;
        decision.caret_after = uint32_t(typed.size());
        return decision;
    }
    return std::nullopt;
}

std::optional<PairSpan> AutopairEngine::pair_around(EditorBuffer& buffer,
                                                    const Selection& selection) const {
    if (!enabled_ || selection.has_range()) return std::nullopt;
    const std::string& text = buffer.text();
    const uint32_t caret = selection.caret();
    for (const AutopairRule* rule : longest_first(rules_, true)) {
        if (ends_with_at(text, caret, rule->open) &&
            starts_with_at(text, caret, rule->close)) {
            return PairSpan{uint32_t(rule->open.size()), uint32_t(rule->close.size())};
        }
    }
    if (tag_pairs_) return autopairing::tags::pair_around_tag(buffer, selection);
    return std::nullopt;
}

} // namespace bamboo::code_editor::logic