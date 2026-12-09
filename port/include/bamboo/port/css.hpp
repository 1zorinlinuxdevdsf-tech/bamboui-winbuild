#pragma once
// CSS front-end: text -> rules with declarations.
//
// Deliberately small: no dependencies, and only the part of CSS the port
// needs. Selectors support tag / .class / #id / * / descendant chains with
// real combinators (>, +, ~), comma lists and :pseudo-class states. At-rules
// are recorded and skipped.

#include <compare>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace bamboo::port {

struct Declaration {
    std::string prop;
    std::string value;
    bool important = false;
    std::string state;  // "" base, otherwise a pseudo-class name (hover, focus, ...)
};

struct Specificity {
    int ids = 0;
    int classes = 0;
    int types = 0;
    auto operator<=>(const Specificity&) const = default;
};

// One compound of a selector plus how it relates to the compound before it:
// ' ' descendant, '>' child, '+' adjacent sibling, '~' general sibling.
struct SelectorPart {
    // kind "" tag, "." class, "#" id, ":" pseudo, "*" universal.
    std::vector<std::pair<std::string, std::string>> tokens;
    char combinator = ' ';
};

struct Rule {
    std::string selector;
    // Rightmost compound last, exactly like a browser matches it.
    std::vector<SelectorPart> chain;
    Specificity specificity;
    int order = 0;
    std::string state;
    std::string media;
    std::vector<Declaration> declarations;
};

struct CssScan {
    std::vector<Rule> rules;
    std::vector<std::string> notes;
};

// Splits on `sep` ignoring separators inside parentheses or quotes.
std::vector<std::string> split_top_level(std::string_view text, char sep);

std::vector<Declaration> parse_declarations(std::string_view body, std::string_view state = {});

CssScan parse_stylesheet(std::string_view css, int order_start = 0);

} // namespace bamboo::port
