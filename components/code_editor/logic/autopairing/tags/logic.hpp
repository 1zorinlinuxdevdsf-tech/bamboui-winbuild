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