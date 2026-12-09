#include "registry.hpp"

#include "bracket_match/bracket_match_decoration.hpp"
#include "folds/fold_decoration.hpp"
#include "highlight/highlight_decoration.hpp"
#include "indent_guides/indent_guide_decoration.hpp"
#include "word_highlight/word_highlight_decoration.hpp"

namespace bamboo::code_editor::logic::decorations {

std::vector<std::unique_ptr<Decoration>> make_decorations(const SyntaxEngine& syntax) {
    std::vector<std::unique_ptr<Decoration>> out;
    if (syntax.has_highlights()) out.push_back(std::make_unique<HighlightDecoration>());
    // Guides work without a grammar too (whitespace fallback in the engine).
    out.push_back(std::make_unique<IndentGuideDecoration>());
    if (syntax.has_folds()) out.push_back(std::make_unique<FoldDecoration>());
    out.push_back(std::make_unique<BracketMatchDecoration>());
    out.push_back(std::make_unique<WordHighlightDecoration>());
    return out;
}

} // namespace bamboo::code_editor::logic::decorations
