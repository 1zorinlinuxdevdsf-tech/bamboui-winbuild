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
#include <bamboo/components/markdown/MarkdownDocument.hpp>
#include <bamboo/components/markdown/MarkdownTypes.hpp>

#include <cstdint>
#include <map>
#include <set>
#include <string>
#include <string_view>
#include <vector>

#include "line_model.hpp"
#include "unicode.hpp"

// Shared by the block and inline phases of the parser. Not public API.
namespace bamboo::markdown::detail {

struct InlineContext {
    const Options* options = nullptr;
    const std::map<std::string, std::pair<std::string, std::string>, std::less<>>* references = nullptr;
    const std::set<std::string, std::less<>>* footnote_labels = nullptr;
    // Labels in first-reference order; the footnote number is index + 1.
    std::vector<std::string>* footnote_order = nullptr;
    const std::vector<MarkdownExtension>* extensions = nullptr;
    // Optional exact byte map for the source buffer being parsed (index i ->
    // source offset of text byte i). When set, inline ranges use it instead
    // of base + local offset.
    const std::vector<uint32_t>* source_map = nullptr;
    size_t map_begin = 0;
    // Inline footnotes (^[text]) are collected as paragraph blocks under a
    // generated label and merged into Document::footnotes after the pass.
    std::map<std::string, Block, std::less<>>* inline_footnotes = nullptr;
    int* inline_footnote_counter = nullptr;
    int depth = 0;
    size_t* inline_budget = nullptr;
};

std::vector<Inline> parse_inlines(std::string_view text, uint32_t base, const InlineContext& cx);

// Lowercased, whitespace-collapsed link label (CommonMark label matching,
// Unicode case-folded).
std::string normalize_label(std::string_view label);
// Unescapes backslash escapes and entities (link destinations, titles).
std::string unescape(std::string_view s);
const char* emoji_for(std::string_view name);
// Extension emoji overrides/additions (checked before the built-in table).
const char* emoji_for_extension(std::string_view name,
                                const std::vector<MarkdownExtension>* extensions);

inline bool is_space(char c) { return c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == '\f' || c == '\v'; }
inline bool is_ascii_punct(char c) {
    return (c >= '!' && c <= '/') || (c >= ':' && c <= '@') || (c >= '[' && c <= '`') ||
           (c >= '{' && c <= '~');
}
inline bool is_alnum(char c) {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9');
}
inline char lower(char c) { return (c >= 'A' && c <= 'Z') ? char(c - 'A' + 'a') : c; }
inline bool starts_with(std::string_view s, std::string_view p) { return s.substr(0, p.size()) == p; }
inline bool starts_with_ci(std::string_view s, std::string_view p) {
    if (s.size() < p.size()) return false;
    for (size_t i = 0; i < p.size(); ++i) {
        if (lower(s[i]) != lower(p[i])) return false;
    }
    return true;
}
inline std::string_view trim(std::string_view s) {
    while (!s.empty() && is_space(s.front())) s.remove_prefix(1);
    while (!s.empty() && is_space(s.back())) s.remove_suffix(1);
    return s;
}
inline std::string_view trim_left(std::string_view s) {
    while (!s.empty() && is_space(s.front())) s.remove_prefix(1);
    return s;
}

// Combined extension list: global registry snapshot followed by local ones.
std::vector<MarkdownExtension> combined_extensions(const std::vector<MarkdownExtension>& local);
// Monotonic generation of the global ExtensionRegistry (invalidates parse_cached).
uint64_t extension_generation();

// Merged fence renderer lookup (local wins over global).
std::function<Element(Ui&, const CodeBlockInfo&)> find_fence_renderer(
    std::string_view language, const std::vector<MarkdownExtension>& extensions);
std::vector<Token> run_extensions_highlighter(std::string_view language,
                                              std::string_view code,
                                              const std::vector<MarkdownExtension>& extensions);

} // namespace bamboo::markdown::detail
