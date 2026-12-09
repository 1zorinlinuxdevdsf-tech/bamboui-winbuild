#include "logic.hpp"

namespace bamboo::code_editor::logic::autopairing::comment {

std::vector<AutopairRule> rules() {
    return {
        {"/*", "*/"},
        {"<!--", "-->"},
    };
}

} // namespace bamboo::code_editor::logic::autopairing::comment