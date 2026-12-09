#pragma once

#include "autopairing.hpp"

#include <vector>

namespace bamboo::code_editor::logic::autopairing {

// The built-in rule table every editor starts from: one folder per pair
// type under logic/autopairing/ (brackets, quotes, markdown, comment),
// aggregated here like the decorations registry. Dynamic tag closing
// lives in tags/ and is consulted by the engine directly.
std::vector<AutopairRule> default_autopair_rules();

} // namespace bamboo::code_editor::logic::autopairing