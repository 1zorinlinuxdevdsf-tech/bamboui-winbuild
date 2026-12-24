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

#include "logic.hpp"

namespace bamboo::code_editor::logic::autopairing::tags {

namespace {

bool is_name_start(char c) {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z');
}

bool is_name_char(char c) {
    return is_name_start(c) || (c >= '0' && c <= '9') || c == '-' || c == '_' ||
           c == '.' || c == ':';
}

bool is_word_byte(char c) {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
           (c >= '0' && c <= '9') || c == '_';
}

// Finds "<name ..." ending at `segment_end`: a '<' whose next char starts a
// tag name, no '<' / '>' / newline inside the segment, not self-closed
// (segment does not end with '/'), and '<' not glued to a word character
// (so comparisons like a<b never look like tags). Returns the '<' offset
// and the tag name.
std::optional<std::pair<uint32_t, std::string>> scan_open_tag(const std::string& text,
                                                              uint32_t segment_end) {
    if (segment_end == 0 || segment_end > text.size()) return std::nullopt;
    if (text[segment_end - 1] == '/') return std::nullopt;
    uint32_t lt = segment_end;
    while (lt > 0 && text[lt - 1] != '<') {
        const char c = text[lt - 1];
        if (c == '>' || c == '\n') return std::nullopt;
        --lt;
    }
    if (lt == 0 || text[lt - 1] != '<') return std::nullopt;
    --lt; // offset of '<'
    if (lt > 0 && is_word_byte(text[lt - 1])) return std::nullopt;
    if (lt + 1 >= segment_end || !is_name_start(text[lt + 1])) return std::nullopt;
    std::string name;
    for (uint32_t i = lt + 1; i < segment_end && is_name_char(text[i]); ++i)
        name += text[i];
    if (name.empty()) return std::nullopt;
    return std::pair<uint32_t, std::string>{lt, std::move(name)};
}

} // namespace

std::optional<AutopairDecision> try_close_tag(EditorBuffer& buffer,
                                              const Selection& selection) {
    if (selection.has_range()) return std::nullopt;
    const std::string& text = buffer.text();
    const auto found = scan_open_tag(text, selection.caret());
    if (!found) return std::nullopt;
    AutopairDecision decision;
    decision.kind = AutopairDecision::Kind::Insert;
    decision.text = "></" + found->second + ">";
    decision.caret_after = 1;
    return decision;
}

std::optional<PairSpan> pair_around_tag(EditorBuffer& buffer, const Selection& selection) {
    if (selection.has_range()) return std::nullopt;
    const std::string& text = buffer.text();
    const uint32_t caret = selection.caret();
    if (caret == 0 || caret >= text.size() || text[caret - 1] != '>')
        return std::nullopt;
    const auto found = scan_open_tag(text, caret - 1);
    if (!found) return std::nullopt;
    const std::string close = "</" + found->second + ">";
    if (caret + close.size() > text.size() ||
        text.compare(caret, close.size(), close) != 0)
        return std::nullopt;
    PairSpan span;
    span.open_len = caret - found->first;
    span.close_len = uint32_t(close.size());
    return span;
}

} // namespace bamboo::code_editor::logic::autopairing::tags