#include "registry.hpp"

#include "brackets/logic.hpp"
#include "comment/logic.hpp"
#include "markdown/logic.hpp"
#include "quotes/logic.hpp"

#include <utility>

namespace bamboo::code_editor::logic::autopairing {

std::vector<AutopairRule> default_autopair_rules() {
    std::vector<AutopairRule> out;
    const auto append = [&out](std::vector<AutopairRule> rules) {
        out.insert(out.end(), std::make_move_iterator(rules.begin()),
                   std::make_move_iterator(rules.end()));
    };
    append(brackets::rules());
    append(quotes::rules());
    append(markdown::rules());
    append(comment::rules());
    // Tags are dynamic (see tags/logic.cpp) and handled by the engine
    // directly, so they contribute no static rules here.
    return out;
}

} // namespace bamboo::code_editor::logic::autopairing