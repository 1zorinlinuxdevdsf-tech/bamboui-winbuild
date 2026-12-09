#include "logic.hpp"

namespace bamboo::code_editor::logic::autopairing::quotes {

std::vector<AutopairRule> rules() {
    return {
        {"\"", "\""},
        {"'", "'"},
        {"`", "`"},
        {"\xE2\x80\x9C", "\xE2\x80\x9D"},
        {"\xE2\x80\x98", "\xE2\x80\x99"},
        {"\xC2\xAB", "\xC2\xBB"},
    };
}

} // namespace bamboo::code_editor::logic::autopairing::quotes