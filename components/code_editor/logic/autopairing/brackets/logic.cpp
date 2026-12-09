#include "logic.hpp"

namespace bamboo::code_editor::logic::autopairing::brackets {

std::vector<AutopairRule> rules() {
    return {
        {"(", ")"},
        {"[", "]"},
        {"{", "}"},
        // Fullwidth and CJK brackets (UTF-8 bytes).
        {"\xEF\xBC\x88", "\xEF\xBC\x89"},
        {"\xEF\xBC\xBB", "\xEF\xBC\xBD"},
        {"\xEF\xBD\x9B", "\xEF\xBD\x9D"},
        {"\xE3\x80\x90", "\xE3\x80\x91"},
        {"\xE3\x80\x8A", "\xE3\x80\x8B"},
        {"\xE3\x80\x88", "\xE3\x80\x89"},
        {"\xE3\x80\x8C", "\xE3\x80\x8D"},
        {"\xE3\x80\x8E", "\xE3\x80\x8F"},
        {"\xE3\x80\x94", "\xE3\x80\x95"},
    };
}

} // namespace bamboo::code_editor::logic::autopairing::brackets