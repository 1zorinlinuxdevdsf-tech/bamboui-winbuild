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

#include "registry.hpp"

#include "bracket_match/bracket_match_decoration.hpp"
#include "folds/fold_decoration.hpp"
#include "underline/underline_decoration.hpp"
#include "highlight/highlight_decoration.hpp"
#include "indent_guides/indent_guide_decoration.hpp"
#include "whitespace/whitespace_decoration.hpp"
#include "word_highlight/word_highlight_decoration.hpp"

namespace bamboo::code_editor::logic::decorations {

std::vector<std::unique_ptr<Decoration>> make_decorations(
    const SyntaxEngine& syntax, const std::vector<EditorUnderline>& underlines) {
    std::vector<std::unique_ptr<Decoration>> out;
    if (syntax.has_highlights()) out.push_back(std::make_unique<HighlightDecoration>());
    // Guides work without a grammar too (whitespace fallback in the engine).
    out.push_back(std::make_unique<IndentGuideDecoration>());
    // Always in the stack: the mode (none/selection/all) decides whether it
    // emits anything, so the host toggles it with props or the runtime API
    // without rebuilding the decoration stack.
    out.push_back(std::make_unique<WhitespaceDecoration>());
    if (syntax.has_folds()) out.push_back(std::make_unique<FoldDecoration>());
    out.push_back(std::make_unique<UnderlineDecoration>(&underlines));
    out.push_back(std::make_unique<BracketMatchDecoration>());
    out.push_back(std::make_unique<WordHighlightDecoration>());
    return out;
}

} // namespace bamboo::code_editor::logic::decorations
