#pragma once
#include <bamboo/anim/Motion.hpp>

namespace bamboo {

struct Manifest;
class Props;

namespace anim {

// Applies the generic roles of a component manifest (hover, hover_transition,
// press, click, toggle, loop, enter) to the component root right after its
// builder returns. Component-specific roles (state, caret, menu_drop, ...) are
// ignored here and consumed by the component code itself via
// ComponentRegistry::animation().
void wire_component_animations(Ui& ui, const Manifest& manifest, Element& root,
                               const Props& props);

} // namespace anim
} // namespace bamboo
