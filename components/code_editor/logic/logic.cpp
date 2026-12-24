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

#include <bamboo/components/code_editor/CodeSyntax.hpp>

namespace bamboo::code_editor {

namespace {

enum SpanKind { kNormal, kComment, kString, kChar, kPreproc };

struct Span {
    size_t start;
    size_t len;
    SpanKind kind;
};

} // namespace

std::vector<TextRun> BuiltinCppSyntax::provide(const std::string& text) const {
    const size_t n = text.size();
    // Raw spans: only the special regions (comments, strings, chars, preprocessor lines).
    std::vector<Span> raw;
    size_t i = 0;
    while (i < n) {
        char c = text[i];
        if (c == '/' && i + 1 < n && text[i + 1] == '/') {
            size_t j = i;
            while (j < n && text[j] != '\n') ++j;
            raw.push_back({i, j - i, kComment});
            i = j;
        } else if (c == '/' && i + 1 < n && text[i + 1] == '*') {
            size_t j = text.find("*/", i + 2);
            if (j == std::string::npos) {
                raw.push_back({i, n - i, kComment});
                i = n;
            } else {
                size_t end = j + 2;
                raw.push_back({i, end - i, kComment});
                i = end;
            }
        } else if (c == '"') {
            size_t j = i + 1;
            while (j < n && text[j] != '"') {
                if (text[j] == '\\') ++j;
                ++j;
            }
            size_t end = (j < n) ? j + 1 : n;
            raw.push_back({i, end - i, kString});
            i = end;
        } else if (c == '\'') {
            size_t j = i + 1;
            while (j < n && text[j] != '\'') {
                if (text[j] == '\\') ++j;
                ++j;
            }
            size_t end = (j < n) ? j + 1 : n;
            raw.push_back({i, end - i, kChar});
            i = end;
        } else if (c == '#' && (i == 0 || text[i - 1] == '\n')) {
            size_t j = i;
            while (j < n && text[j] != '\n') ++j;
            raw.push_back({i, j - i, kPreproc});
            i = j;
        } else {
            ++i;
        }
    }

    // Tile the text: fill the gaps with kNormal spans.
    std::vector<Span> spans;
    size_t pos = 0;
    for (const Span& s : raw) {
        if (s.start > pos) spans.push_back({pos, s.start - pos, kNormal});
        spans.push_back(s);
        pos = s.start + s.len;
    }
    if (pos < n) spans.push_back({pos, n - pos, kNormal});

    // Merge adjacent spans with the same kind into runs.
    std::vector<TextRun> runs;
    size_t idx = 0;
    while (idx < spans.size()) {
        size_t j = idx;
        while (j < spans.size() && spans[j].kind == spans[idx].kind) ++j;
        TextRun run;
        run.text = text.substr(spans[idx].start,
                               spans[j - 1].start + spans[j - 1].len - spans[idx].start);
        if (spans[idx].kind == kComment) run.italic = true;
        if (spans[idx].kind == kString || spans[idx].kind == kChar) run.code = true;
        if (spans[idx].kind == kPreproc) run.weight = FontWeight::SemiBold;
        runs.push_back(run);
        idx = j;
    }
    return runs;
}

std::unique_ptr<CodeSyntaxProvider> g_custom_syntax;

void set_custom_syntax_provider(std::unique_ptr<CodeSyntaxProvider> provider) {
    g_custom_syntax = std::move(provider);
}

const CodeSyntaxProvider* active_syntax_provider() {
    if (g_custom_syntax) return g_custom_syntax.get();
    static BuiltinCppSyntax builtin;
    return &builtin;
}

std::vector<TextRun> syntax_runs(const std::string& text, const std::string& syntax) {
    if (syntax == "none") return {};
    if (syntax == "cpp") {
        static BuiltinCppSyntax builtin;
        return builtin.provide(text);
    }
    // "custom": use the installed custom provider, falling back to builtin.
    const CodeSyntaxProvider* provider = active_syntax_provider();
    if (!provider) return {};
    return provider->provide(text);
}

} // namespace bamboo::code_editor
