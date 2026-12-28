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
#include <bamboo/components/code_editor/SyntaxProvider.hpp>
#include <bamboo/components/markdown/MarkdownTypes.hpp>

#include <string_view>
#include <vector>

namespace bamboo::markdown::detail {

// Tokens from a host SyntaxProvider (tree-sitter), mapped to TokenKind.
// Empty when the provider has no grammar/query for the language or fails.
std::vector<Token> highlight_with_provider(const code_editor::SyntaxProvider& provider,
                                           std::string_view language,
                                           std::string_view code);

// Bounded thread-safe token cache keyed by provider pointer, language and
// code hash (exact strings verified on hit).
std::vector<Token> highlight_cached(std::string_view language, std::string_view code,
                                    const code_editor::SyntaxProvider* provider,
                                    const std::vector<MarkdownExtension>& extensions);
void clear_highlight_cache();

} // namespace bamboo::markdown::detail
