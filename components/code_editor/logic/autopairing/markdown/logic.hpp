#pragma once

#include "../autopairing.hpp"

#include <vector>

namespace bamboo::code_editor::logic::autopairing::markdown {

// Markdown emphasis pairs: **bold**, __bold__, ~~strikethrough~~.
std::vector<AutopairRule> rules();

} // namespace bamboo::code_editor::logic::autopairing::markdown