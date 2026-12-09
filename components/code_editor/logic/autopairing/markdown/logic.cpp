#include "logic.hpp"

namespace bamboo::code_editor::logic::autopairing::markdown {

std::vector<AutopairRule> rules() {
    return {
        {"**", "**"},
        {"__", "__"},
        {"~~", "~~"},
    };
}

} // namespace bamboo::code_editor::logic::autopairing::markdown