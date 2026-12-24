// Copyright 2026 BamboUI Contributors
//
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
//
//     http://www.apache.org/licenses/LICENSE-2.0
//
// Unless required by applicable law or agreed to in writing, software
// distributed under the License is distributed on an "AS IS" BASIS,
// WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
// See the License for the specific language governing permissions and
// limitations under the License.
//
// SPDX-License-Identifier: Apache-2.0

#include <bamboo/port/css.hpp>

#include <algorithm>
#include <cctype>
#include <set>

namespace bamboo::port {
namespace {

bool is_space(char c) {
    return c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == '\f';
}

bool is_ident_char(char c) {
    return std::isalnum(static_cast<unsigned char>(c)) || c == '_' || c == '-' ||
           static_cast<unsigned char>(c) >= 128;
}

std::string trim(std::string_view text) {
    std::size_t begin = 0;
    std::size_t end = text.size();
    while (begin < end && is_space(text[begin])) ++begin;
    while (end > begin && is_space(text[end - 1])) --end;
    return std::string(text.substr(begin, end - begin));
}

std::string lower_ascii(std::string_view text) {
    std::string out(text);
    for (char& c : out) {
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    }
    return out;
}

std::string strip_comments(std::string_view css) {
    std::string out;
    out.reserve(css.size());
    std::size_t i = 0;
    while (i < css.size()) {
        if (css[i] == '/' && i + 1 < css.size() && css[i + 1] == '*') {
            const std::size_t end = css.find("*/", i + 2);
            out += ' ';
            if (end == std::string_view::npos) break;
            i = end + 2;
            continue;
        }
        out += css[i++];
    }
    return out;
}

// Dynamic pseudo-classes are captured as paint states (hover today); the rest
// are structural and take part in matching.
// Legacy single-colon syntax for pseudo-elements (`:before`, `:after`, ...).
// These are not element states: their declarations describe a generated box
// that has no element to attach to, so the whole rule must be skipped.
bool is_legacy_pseudo_element(std::string_view name) {
    static const std::set<std::string, std::less<>> kElements = {
        "before",     "after",       "first-line", "first-letter", "selection",
        "placeholder", "marker",     "backdrop",   "file-selector-button",
        "cue",        "part",        "slotted"};
    return kElements.find(name) != kElements.end();
}

bool is_state_pseudo(std::string_view name) {
    static const std::set<std::string, std::less<>> kStates = {
        "hover",      "focus",        "active",      "visited",     "focus-visible",
        "focus-within", "checked",    "disabled",    "enabled",     "target",
        "link",       "any-link",     "required",    "optional",    "valid",
        "invalid",    "indeterminate", "default",    "in-range",    "out-of-range",
        "user-valid", "user-invalid", "autofill",    "open",        "closed",
        "modal",      "fullscreen",   "playing",     "paused",      "defined"};
    return kStates.find(name) != kStates.end();
}

struct Compound {
    std::vector<std::pair<std::string, std::string>> tokens;
    std::string state;
    bool pseudo_element = false;
    std::vector<std::string> notes;
};

Compound parse_compound(std::string_view text) {
    Compound out;
    std::size_t i = 0;
    while (i < text.size()) {
        const char c = text[i];
        if (c == '*') {
            out.tokens.emplace_back("*", "*");
            ++i;
            continue;
        }
        if (c == ':') {
            const bool double_colon = (i + 1 < text.size() && text[i + 1] == ':');
            std::size_t j = i + (double_colon ? 2 : 1);
            const std::size_t start = j;
            while (j < text.size() && is_ident_char(text[j])) ++j;
            std::string name = lower_ascii(text.substr(start, j - start));
            std::string arguments;
            if (j < text.size() && text[j] == '(') {
                const std::size_t open = j;
                int depth = 0;
                while (j < text.size()) {
                    if (text[j] == '(') {
                        ++depth;
                    } else if (text[j] == ')') {
                        --depth;
                        if (depth == 0) {
                            ++j;
                            break;
                        }
                    }
                    ++j;
                }
                arguments = std::string(text.substr(open, j - open));
            }
            i = j;

            if (double_colon) {
                out.pseudo_element = true;
                continue;
            }
            if (name.empty()) continue;
            if (is_legacy_pseudo_element(name)) {
                out.pseudo_element = true;
                continue;
            }
            if (is_state_pseudo(name)) {
                out.state = name;
                continue;
            }
            // Structural / functional pseudo: matched by the cascade.
            out.tokens.emplace_back(":", name + arguments);
            if (name == "is" || name == "where" || name == "has" || name == "nth-child" ||
                name == "nth-of-type" || name == "nth-last-child") {
                out.notes.push_back("pseudo-class :" + name + arguments +
                                    " is approximated (matched as always true)");
            }
            continue;
        }
        if (c == '[') {
            const std::size_t close = text.find(']', i + 1);
            if (close == std::string_view::npos) {
                ++i;
                continue;
            }
            std::string inner = trim(text.substr(i + 1, close - i - 1));
            std::string attr_name;
            std::size_t k = 0;
            while (k < inner.size() && (is_ident_char(inner[k]) || inner[k] == ':')) {
                attr_name += inner[k++];
            }
            std::string op;
            if (k + 1 < inner.size() && (inner[k] == '*' || inner[k] == '^' ||
                                         inner[k] == '$' || inner[k] == '~' ||
                                         inner[k] == '|') && inner[k + 1] == '=') {
                op = std::string(1, inner[k]) + "=";
                k += 2;
            } else if (k < inner.size() && inner[k] == '=') {
                op = "=";
                ++k;
            }
            std::string value = trim(inner.substr(k));
            if (value.size() >= 2 && (value.front() == '"' || value.front() == '\'') &&
                value.back() == value.front()) {
                value = value.substr(1, value.size() - 2);
            }
            // Case-insensitive flag: [attr="x" i]
            if (value.size() > 2 && value[value.size() - 2] == ' ') {
                const char flag = static_cast<char>(std::tolower(
                    static_cast<unsigned char>(value.back())));
                if (flag == 'i') value = trim(value.substr(0, value.size() - 2));
            }
            const std::string payload =
                lower_ascii(attr_name) + '\x1f' + op + '\x1f' + lower_ascii(value);
            out.tokens.emplace_back("[", payload);
            i = close + 1;
            continue;
        }
        if (c == '#' || c == '.') {
            std::size_t j = i + 1;
            while (j < text.size() && is_ident_char(text[j])) ++j;
            if (j > i + 1) {
                out.tokens.emplace_back(std::string(1, c),
                                        std::string(text.substr(i + 1, j - i - 1)));
            }
            i = j;
            continue;
        }
        if (is_ident_char(c)) {
            std::size_t j = i;
            while (j < text.size() && is_ident_char(text[j])) ++j;
            out.tokens.emplace_back(std::string(), lower_ascii(text.substr(i, j - i)));
            i = j;
            continue;
        }
        ++i;  // stray characters
    }
    return out;
}

struct Selector {
    std::vector<SelectorPart> chain;
    std::string state;
    bool pseudo_element = false;
    Specificity specificity;
    std::vector<std::string> notes;
};

// Splits one selector into compounds, keeping the combinator that precedes
// each one. Combinators are real relations now, not normalized to descendant.
std::vector<std::pair<std::string, char>> split_selector_parts(std::string_view selector) {
    std::vector<std::pair<std::string, char>> out;
    std::string current;
    char pending = ' ';
    int depth = 0;
    char quote = 0;
    for (char c : selector) {
        if (quote) {
            current += c;
            if (c == quote) quote = 0;
            continue;
        }
        if (c == '"' || c == '\'') {
            quote = c;
            current += c;
            continue;
        }
        if (c == '(') ++depth;
        if (c == ')' && depth > 0) --depth;
        if (depth == 0 && (c == '>' || c == '+' || c == '~')) {
            if (!current.empty()) {
                out.emplace_back(current, pending);
                current.clear();
            }
            pending = c;
            continue;
        }
        if (depth == 0 && is_space(c)) {
            if (!current.empty()) {
                out.emplace_back(current, pending);
                current.clear();
                pending = ' ';
            }
            continue;
        }
        current += c;
    }
    if (!current.empty()) out.emplace_back(current, pending);
    return out;
}

Selector parse_selector(std::string_view selector) {
    Selector out;
    for (const auto& [text, combinator] : split_selector_parts(selector)) {
        Compound compound = parse_compound(text);
        for (const std::string& note : compound.notes) out.notes.push_back(note);
        if (compound.pseudo_element) out.pseudo_element = true;
        if (!compound.state.empty()) out.state = compound.state;
        // A bare `:hover` (or another state) still applies to anything.
        if (compound.tokens.empty() && !compound.state.empty()) {
            compound.tokens.emplace_back("*", "*");
        }
        if (compound.tokens.empty()) continue;
        for (const auto& [kind, name] : compound.tokens) {
            if (kind == "#") {
                ++out.specificity.ids;
            } else if (kind == "." || kind == ":" || kind == "[") {
                ++out.specificity.classes;
            } else if (kind.empty()) {
                ++out.specificity.types;
            }
        }
        SelectorPart part;
        part.tokens = std::move(compound.tokens);
        part.combinator = out.chain.empty() ? ' ' : combinator;
        out.chain.push_back(std::move(part));
    }
    return out;
}

std::vector<std::pair<std::string, std::string>> collect_blocks(std::string_view css) {
    std::vector<std::pair<std::string, std::string>> blocks;
    int depth = 0;
    char quote = 0;
    std::size_t prelude_start = 0;
    std::size_t body_start = 0;
    std::string prelude;
    for (std::size_t i = 0; i < css.size(); ++i) {
        const char c = css[i];
        if (quote) {
            if (c == quote) quote = 0;
            continue;
        }
        if (c == '"' || c == '\'') {
            quote = c;
            continue;
        }
        if (c == '{') {
            if (depth == 0) {
                prelude = trim(css.substr(prelude_start, i - prelude_start));
                body_start = i + 1;
            }
            ++depth;
        } else if (c == '}') {
            if (depth > 0) --depth;
            if (depth == 0) {
                blocks.emplace_back(prelude, std::string(css.substr(body_start, i - body_start)));
                prelude_start = i + 1;
            }
        }
    }
    return blocks;
}

} // namespace

std::vector<std::string> split_top_level(std::string_view text, char sep) {
    std::vector<std::string> parts;
    std::string current;
    int depth = 0;
    char quote = 0;
    for (char c : text) {
        if (quote) {
            current += c;
            if (c == quote) quote = 0;
            continue;
        }
        if (c == '"' || c == '\'') {
            quote = c;
            current += c;
            continue;
        }
        if (c == '(') {
            ++depth;
        } else if (c == ')') {
            depth = std::max(0, depth - 1);
        }
        if (c == sep && depth == 0) {
            parts.push_back(current);
            current.clear();
        } else {
            current += c;
        }
    }
    parts.push_back(current);
    return parts;
}

std::vector<Declaration> parse_declarations(std::string_view body, std::string_view state) {
    std::vector<Declaration> declarations;
    for (const std::string& chunk : split_top_level(body, ';')) {
        const std::size_t colon = chunk.find(':');
        if (colon == std::string::npos) continue;
        Declaration declaration;
        declaration.prop = lower_ascii(trim(std::string_view(chunk).substr(0, colon)));
        declaration.value = trim(std::string_view(chunk).substr(colon + 1));
        declaration.state = std::string(state);
        if (declaration.prop.empty() || declaration.value.empty()) continue;

        const std::string lowered = lower_ascii(declaration.value);
        const std::string important = "!important";
        if (lowered.size() >= important.size() &&
            lowered.compare(lowered.size() - important.size(), important.size(), important) == 0) {
            declaration.important = true;
            declaration.value = trim(declaration.value.substr(0, declaration.value.size() - important.size()));
        }
        declarations.push_back(std::move(declaration));
    }
    return declarations;
}

CssScan parse_stylesheet(std::string_view css, int order_start) {
    CssScan scan;
    const std::string cleaned = strip_comments(css);
    int order = order_start;

    const auto handle = [&](auto&& self, std::string prelude, const std::string& body,
                            const std::string& media) -> void {
        prelude = trim(prelude);
        if (!prelude.empty() && prelude.front() == '@') {
            std::size_t name_end = 1;
            while (name_end < prelude.size() &&
                   (is_ident_char(prelude[name_end]) || prelude[name_end] == '-')) {
                ++name_end;
            }
            const std::string name = lower_ascii(prelude.substr(1, name_end - 1));
            if (name == "media" || name == "supports") {
                for (const auto& [inner_prelude, inner_body] : collect_blocks(body)) {
                    self(self, inner_prelude, inner_body, media.empty() ? prelude : media);
                }
            } else if (name == "keyframes" || name == "-webkit-keyframes" || name == "font-face" ||
                       name == "page" || name == "counter-style") {
                scan.notes.push_back("at-rule @" + name + " skipped");
            } else if (name == "import") {
                scan.notes.push_back("@import skipped: " + prelude);
            } else if (!name.empty()) {
                scan.notes.push_back("unknown at-rule @" + name + " skipped");
            }
            return;
        }

        for (const std::string& piece : split_top_level(prelude, ',')) {
            const std::string selector_text = trim(piece);
            if (selector_text.empty()) continue;
            Selector selector = parse_selector(selector_text);
            for (const std::string& note : selector.notes) scan.notes.push_back(note);
            if (selector.chain.empty()) continue;
            if (selector.pseudo_element) {
                scan.notes.push_back("pseudo-element in '" + selector_text + "' skipped");
                continue;
            }
            std::vector<Declaration> declarations = parse_declarations(body, selector.state);
            if (declarations.empty()) continue;

            Rule rule;
            rule.selector = selector_text;
            rule.chain = std::move(selector.chain);
            rule.specificity = selector.specificity;
            rule.order = order++;
            rule.state = selector.state;
            rule.media = media;
            rule.declarations = std::move(declarations);
            scan.rules.push_back(std::move(rule));
        }
    };

    for (const auto& [prelude, body] : collect_blocks(cleaned)) {
        handle(handle, prelude, body, "");
    }
    return scan;
}

} // namespace bamboo::port
