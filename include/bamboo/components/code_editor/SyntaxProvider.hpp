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

#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace bamboo::code_editor {

// The editor asks, the host answers. BamboUI defines this interface; an
// application (Scrakk Studio, an example, a test) implements it from whatever
// source it likes: bundled grammars, dlopen'd parsers, .sef packages, WASM.
//
// The editor never ships grammars itself: with no provider attached, or a
// language the provider does not know, the editor is plain text.
struct GrammarHandle {
    void* parser = nullptr; // host payload (e.g. const TSLanguage*)
    explicit operator bool() const { return parser != nullptr; }
};

struct LangConfig {
    std::string line_comment;                    // "#" / "//"
    std::string block_comment_start;             // "/*" (empty when none)
    std::string block_comment_end;               // "*/"
    std::vector<std::pair<std::string, std::string>> brackets; // (open, close)
    std::string indent_unit = "    ";            // one indent level, visual
    // True for markup/host languages where typing '>' after `<name ...>`
    // should insert the matching closing tag. Hosts decide per language, so
    // C++/Rust generics never get HTML-style tag completion.
    bool tag_pairs = false;
};

class SyntaxProvider {
public:
    virtual ~SyntaxProvider() = default;

    // Grammar for a language id. The handle stays owned by the provider.
    virtual GrammarHandle grammar_for(std::string_view lang_id) const = 0;

    // Query source (.scm text) for a kind: "highlights", "indent", "folds",
    // "injections", "locals", ... Absent kind = that decoration is off.
    virtual std::optional<std::string> query_for(std::string_view lang_id,
                                                 std::string_view kind) const = 0;

    virtual LangConfig config_for(std::string_view /*lang_id*/) const { return {}; }
};

} // namespace bamboo::code_editor
