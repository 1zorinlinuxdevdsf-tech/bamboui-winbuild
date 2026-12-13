#pragma once

#include "decoration.hpp"

#include <memory>
#include <vector>

namespace bamboo::code_editor::logic::decorations {

// Builds the decoration stack for the current syntax source: highlight /
// indent guides / folds only when the provider supplies those queries;
// bracket match and word highlight are syntax-free core decorations.
std::vector<std::unique_ptr<Decoration>> make_decorations(
    const SyntaxEngine& syntax, const std::vector<EditorUnderline>& underlines);

} // namespace bamboo::code_editor::logic::decorations
