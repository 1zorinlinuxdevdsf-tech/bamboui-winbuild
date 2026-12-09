#pragma once

#include "../autopairing.hpp"

#include <vector>

namespace bamboo::code_editor::logic::autopairing::comment {

// Multi-character comment pairs: /* ... */ and <!-- ... -->.
std::vector<AutopairRule> rules();

} // namespace bamboo::code_editor::logic::autopairing::comment