#pragma once
#include <bamboo/components/multilineinput/MultiLineInputTypes.hpp>
#include <bamboo/ui/element.hpp>

namespace bamboo::multilineinput {

// Builds a scrollable, multiline, user-resizable text field with the same
// surface and shortcut configuration as the single-line input.
Element build(const MultilineInputProps& props);

} // namespace bamboo::multilineinput
