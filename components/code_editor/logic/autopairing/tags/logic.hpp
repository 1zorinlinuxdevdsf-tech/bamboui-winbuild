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

#include "../autopairing.hpp"

#include <optional>

namespace bamboo::code_editor::logic::autopairing::tags {

// Dynamic tag pairing (not a static rule): typing '>' right after
// "<name ..." inserts the matching "</name>" after it, the way editors
// close markup tags. Comparisons (a<b) and self-closing tags (<br/>)
// never fire: the name must start the tag right after '<', and '<' must
// not be glued to a word character.
// Called by the engine when the typed char is '>'.
std::optional<AutopairDecision> try_close_tag(EditorBuffer& buffer,
                                              const Selection& selection);

// Span of a completed tag pair straddling the caret (<name ...> | </name>),
// for pair Backspace / Enter expansion.
std::optional<PairSpan> pair_around_tag(EditorBuffer& buffer,
                                        const Selection& selection);

} // namespace bamboo::code_editor::logic::autopairing::tags