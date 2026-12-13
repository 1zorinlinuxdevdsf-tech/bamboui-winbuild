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
