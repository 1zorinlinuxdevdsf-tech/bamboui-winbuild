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

#include "cascade.hpp"

#include <bamboo/port/values.hpp>

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdlib>
#include <optional>
#include <set>
#include <string>
#include <utility>

namespace bamboo::port {
namespace {

// ── declaration expansion ───────────────────────────────────────────────────

using Leaves = std::vector<std::pair<std::string, std::string>>;

const std::vector<std::string> kPadding = {"padding-top", "padding-right", "padding-bottom",
                                           "padding-left"};
const std::vector<std::string> kMargin = {"margin-top", "margin-right", "margin-bottom",
                                          "margin-left"};
const std::vector<std::string> kRadius = {"border-top-left-radius", "border-top-right-radius",
                                          "border-bottom-right-radius",
                                          "border-bottom-left-radius"};

Leaves expand_declaration(std::string_view prop, std::string_view raw, Report& report) {
    const std::string value = trim(raw);

    // Longhand logical sides map onto one physical side each.
    {
        static const std::pair<std::string_view, std::string_view> kLogicalSides[] = {
            {"margin-inline-start", "margin-left"},  {"margin-inline-end", "margin-right"},
            {"margin-block-start", "margin-top"},    {"margin-block-end", "margin-bottom"},
            {"padding-inline-start", "padding-left"},{"padding-inline-end", "padding-right"},
            {"padding-block-start", "padding-top"},  {"padding-block-end", "padding-bottom"},
        };
        for (const auto& [from, to] : kLogicalSides) {
            if (prop == from) return Leaves{{std::string(to), value}};
        }
    }

    if (prop == "padding" || prop == "margin" || prop == "border-radius") {
        const std::vector<std::string>& leaves =
            prop == "padding" ? kPadding : (prop == "margin" ? kMargin : kRadius);
        std::vector<std::string> parts;
        for (const std::string& part : split_top_level(value, ' ')) {
            const std::string trimmed = trim(part);
            if (!trimmed.empty()) parts.push_back(trimmed);
        }
        if (parts.empty()) return {};
        if (parts.size() == 1) parts = {parts[0], parts[0], parts[0], parts[0]};
        else if (parts.size() == 2) parts = {parts[0], parts[1], parts[0], parts[1]};
        else if (parts.size() == 3) parts = {parts[0], parts[1], parts[2], parts[1]};
        Leaves out;
        for (std::size_t i = 0; i < leaves.size() && i < parts.size(); ++i) {
            out.emplace_back(leaves[i], parts[i]);
        }
        return out;
    }

    // CSS logical shorthands: margin-inline/block and padding-inline/block map
    // onto the two physical sides each one controls.
    if (prop == "margin-inline" || prop == "padding-inline" ||
        prop == "margin-block" || prop == "padding-block") {
        std::vector<std::string> parts;
        for (const std::string& part : split_top_level(value, ' ')) {
            const std::string trimmed = trim(part);
            if (!trimmed.empty()) parts.push_back(trimmed);
        }
        if (parts.empty()) return {};
        if (parts.size() == 1) parts = {parts[0], parts[0]};
        const bool padding = prop.rfind("padding", 0) == 0;
        const std::string prefix = padding ? "padding-" : "margin-";
        Leaves out;
        if (prop.find("-inline") != std::string::npos) {
            out.emplace_back(prefix + "left", parts[0]);
            out.emplace_back(prefix + "right", parts[1]);
        } else {
            out.emplace_back(prefix + "top", parts[0]);
            out.emplace_back(prefix + "bottom", parts[1]);
        }
        return out;
    }

    if (prop == "inset" || prop == "inset-x" || prop == "inset-y") {
        // Same four-value grammar as margin; inset-x/y only touch one axis.
        std::vector<std::string> parts;
        for (const std::string& part : split_top_level(value, ' ')) {
            const std::string trimmed = trim(part);
            if (!trimmed.empty()) parts.push_back(trimmed);
        }
        if (parts.empty()) return {};
        if (parts.size() == 1) parts = {parts[0], parts[0], parts[0], parts[0]};
        else if (parts.size() == 2) parts = {parts[0], parts[1], parts[0], parts[1]};
        else if (parts.size() == 3) parts = {parts[0], parts[1], parts[2], parts[1]};
        Leaves out;
        if (prop != "inset-y") {
            out.emplace_back("left", parts[3]);
            out.emplace_back("right", parts[1]);
        }
        if (prop != "inset-x") {
            out.emplace_back("top", parts[0]);
            out.emplace_back("bottom", parts[2]);
        }
        return out;
    }

    if (prop == "background" || prop == "background-image") {
        const std::string lowered = lower_ascii(value);
        if (lowered == "none" || lowered == "transparent") return {};
        const bool gradient = lowered.find("gradient(") != std::string::npos;
        const bool image = lowered.find("url(") != std::string::npos;

        // A background shorthand can mix a color with an image, a position and
        // repeat keywords. The color is the only part a flexbox can paint, so
        // keep it and report the rest instead of dropping the whole value.
        Leaves out;
        for (const std::string& part : split_top_level(value, ' ')) {
            const std::string token = trim(part);
            if (token.empty() || token == "/") continue;
            if (parse_color(token)) {
                out.emplace_back("background-color", token);
                break;
            }
        }
        if (gradient) {
            out.emplace_back("background-image", value);
            report.note("gradient mapped to bg_gradient (first two stops)");
            return out;
        }
        if (image) {
            // Keep the first url() layer: the emitter paints it as an image
            // when --assets found the file. Position/repeat still approximate.
            const std::size_t open = lowered.find("url(");
            const std::size_t close = value.find(')', open);
            if (open != std::string::npos && close != std::string::npos) {
                out.emplace_back("background-image", value.substr(open, close - open + 1));
                report.note("background-image url() mapped to image_path");
            }
            return out;
        }
        if (out.empty()) report.gap("background", "unsupported background value");
        return out;
    }

    if (prop == "flex") {
        // CSS `flex: <grow> <shrink>? <basis>?` expands onto the three fields
        // BamboUI models directly.
        std::string grow = "1";
        std::string shrink = "1";
        std::string basis = "0px";
        if (value == "none") {
            grow = "0";
            shrink = "0";
            basis = "auto";
        } else if (value == "auto" || value == "initial") {
            basis = "auto";
        } else {
            std::vector<std::string> parts;
            for (const std::string& part : split_top_level(value, ' ')) {
                const std::string token = trim(part);
                if (!token.empty()) parts.push_back(token);
            }
            if (!parts.empty()) {
                const auto first = parse_length(parts[0]);
                if (first && first->unit != "num") {
                    basis = parts[0];
                } else {
                    grow = parts[0];
                    if (parts.size() > 1) {
                        const auto second = parse_length(parts[1]);
                        if (second && second->unit != "num") {
                            basis = parts[1];
                        } else {
                            shrink = parts[1];
                            if (parts.size() > 2) basis = parts[2];
                        }
                    }
                }
            }
        }
        return {{"flex-grow", grow}, {"flex-shrink", shrink}, {"flex-basis", basis}};
    }

    if (prop == "border") {
        std::vector<std::string> parts;
        for (const std::string& part : split_top_level(value, ' ')) {
            const std::string trimmed = trim(part);
            if (!trimmed.empty()) parts.push_back(trimmed);
        }
        static const std::vector<std::string> kStyles = {"solid", "dashed", "dotted", "double",
                                                         "groove", "ridge", "inset", "outset",
                                                         "none"};
        if (parts.size() == 1 && lower_ascii(parts[0]) == "none") {
            return {{"border-width", "0px"}};
        }
        std::optional<std::string> width;
        std::optional<std::string> color;
        std::optional<std::string> style;
        for (const std::string& part : parts) {
            const std::string lowered = lower_ascii(part);
            if (parse_color(part)) {
                color = part;
            } else if (std::find(kStyles.begin(), kStyles.end(), lowered) != kStyles.end()) {
                style = lowered;
            } else if (parse_length(part)) {
                width = part;
            } else {
                report.gap("border", "unparsed border token");
            }
        }
        if (style && *style == "none") return {{"border-width", "0px"}};
        if (style && *style != "solid") {
            report.gap("border-style", *style + " approximated as solid");
        }
        Leaves out;
        if (width) out.emplace_back("border-width", *width);
        if (color) out.emplace_back("border-color", *color);
        return out;
    }

    if (prop == "font") {
        // font: [style weight variant] size[/line-height] family
        Leaves out;
        bool size_done = false;
        std::string family;
        for (const std::string& part : split_top_level(value, ' ')) {
            const std::string token = trim(part);
            if (token.empty()) continue;
            if (!size_done) {
                std::string size_token = token;
                std::string line_token;
                if (const std::size_t slash = token.find('/'); slash != std::string::npos) {
                    size_token = token.substr(0, slash);
                    line_token = token.substr(slash + 1);
                }
                const std::string lowered = lower_ascii(size_token);
                if (parse_length(size_token) || lowered == "inherit" || lowered == "initial" ||
                    lowered == "unset") {
                    out.emplace_back("font-size", size_token);
                    if (!line_token.empty()) out.emplace_back("line-height", line_token);
                    size_done = true;
                    continue;
                }
                if (lowered == "italic" || lowered == "oblique") {
                    out.emplace_back("font-style", lowered);
                } else if (lowered == "bold" || lowered == "bolder" || lowered == "lighter" ||
                           (!lowered.empty() && std::isdigit(static_cast<unsigned char>(lowered[0])))) {
                    out.emplace_back("font-weight", lowered);
                }
                // small-caps / condensed / a variant keyword: nothing to map.
                continue;
            }
            if (!family.empty()) family += ' ';
            family += token;
        }
        if (!family.empty()) out.emplace_back("font-family", family);
        return out;
    }

    return {{std::string(prop), value}};
}

// ── selector matching ──────────────────────────────────────────────────────

bool simple_matches(std::string_view compound, const Node& node);

bool attr_selector_matches(std::string_view payload, const Node& node);

bool pseudo_matches(std::string_view spec, const Node& node) {
    const std::size_t open = spec.find('(');
    const std::string name(spec.substr(0, open));
    const std::string args =
        open == std::string_view::npos
            ? std::string()
            : std::string(spec.substr(open + 1, spec.size() - open - 2));

    if (name == "root") return node.parent == nullptr || node.parent->tag == "#root";

    if (name == "first-child" || name == "last-child" || name == "only-child") {
        bool first = true;
        bool last = true;
        if (node.parent != nullptr) {
            bool seen = false;
            for (const auto& sibling : node.parent->children) {
                if (sibling->tag == "#text") continue;  // CSS counts elements
                if (sibling.get() == &node) {
                    seen = true;
                    continue;
                }
                if (!seen) first = false;
                else last = false;
            }
        }
        if (name == "first-child") return first;
        if (name == "last-child") return last;
        return first && last;
    }

    if (name == "not") return !simple_matches(args, node);
    if (name == "is" || name == "where" || name == "matches") {
        for (const std::string& part : split_top_level(args, ',')) {
            if (simple_matches(trim(part), node)) return true;
        }
        return false;
    }
    if (name == "empty") return node.children.empty();

    // `:lang(es)` matches the nearest lang attribute. Every `:lang()` used to
    // match unconditionally, so the last language-specific typography rule in
    // the file won no matter the document language.
    if (name == "lang") {
        std::string lang;
        for (const Node* cursor = &node; cursor != nullptr; cursor = cursor->parent) {
            const std::string value = cursor->attr("lang");
            if (!value.empty()) {
                lang = lower_ascii(value);
                break;
            }
        }
        if (lang.empty()) return false;
        for (const std::string& part : split_top_level(args, ',')) {
            const std::string want = lower_ascii(trim(part));
            if (want.empty()) continue;
            if (lang == want) return true;
            if (lang.size() > want.size() && lang.compare(0, want.size(), want) == 0 &&
                lang[want.size()] == '-') {
                return true;
            }
        }
        return false;
    }

    // State pseudo-classes inside :not()/ :is() are evaluated statically:
    // the page is not hovered, focused or disabled at port time.
    const auto has_attr = [&](std::string_view attr_name) {
        for (const auto& [key, value] : node.attrs) {
            (void)value;
            if (key == attr_name) return true;
        }
        return false;
    };
    if (name == "disabled") {
        if (has_attr("disabled")) return true;
        for (const std::string& cls : node.classes()) {
            if (cls == "disabled") return true;
        }
        return false;
    }
    if (name == "enabled") return !pseudo_matches("disabled", node);
    if (name == "checked") return has_attr("checked");
    static const std::set<std::string, std::less<>> kDynamicStates = {
        "hover",  "focus",   "active",  "visited", "focus-visible",
        "focus-within", "target", "link", "any-link", "required", "optional",
        "valid", "invalid", "open", "closed", "autofill"};
    if (kDynamicStates.find(name) != kDynamicStates.end()) return false;

    // `:has()` needs a real lookahead over descendants. Treating it as always
    // true applies rules whose precondition is missing (Wise's background
    // overlay is one), so the conservative answer is "no match".
    if (name == "has") return false;

    // Anything else (nth-child, lang...) was reported by the CSS parser.
    return true;
}

bool simple_matches(std::string_view compound, const Node& node) {
    std::size_t i = 0;
    while (i < compound.size()) {
        const char c = compound[i];
        if (c == '.' || c == '#') {
            std::size_t j = i + 1;
            while (j < compound.size() &&
                   (std::isalnum(static_cast<unsigned char>(compound[j])) ||
                    compound[j] == '_' || compound[j] == '-')) {
                ++j;
            }
            const std::string name(compound.substr(i + 1, j - i - 1));
            if (c == '#') {
                if (node.attr("id") != name) return false;
            } else {
                bool found = false;
                for (const std::string& cls : node.classes()) {
                    if (cls == name) {
                        found = true;
                        break;
                    }
                }
                if (!found) return false;
            }
            i = j;
            continue;
        }
        if (c == '[') {
            const std::size_t close = compound.find(']', i + 1);
            if (close == std::string_view::npos) return false;
            std::string inner = trim(compound.substr(i + 1, close - i - 1));
            std::string attr_name;
            std::size_t k = 0;
            while (k < inner.size() &&
                   (std::isalnum(static_cast<unsigned char>(inner[k])) ||
                    inner[k] == '-' || inner[k] == '_' || inner[k] == ':')) {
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
            const std::string payload =
                lower_ascii(attr_name) + '\x1f' + op + '\x1f' + lower_ascii(value);
            if (!attr_selector_matches(payload, node)) return false;
            i = close + 1;
            continue;
        }
        if (c == ':') {
            std::size_t j = i + 1;
            while (j < compound.size() &&
                   (std::isalnum(static_cast<unsigned char>(compound[j])) ||
                    compound[j] == '-' || compound[j] == '_')) {
                ++j;
            }
            std::string spec(compound.substr(i + 1, j - i - 1));
            if (j < compound.size() && compound[j] == '(') {
                int depth = 0;
                const std::size_t start = j;
                while (j < compound.size()) {
                    if (compound[j] == '(') {
                        ++depth;
                    } else if (compound[j] == ')') {
                        --depth;
                        if (depth == 0) {
                            ++j;
                            break;
                        }
                    }
                    ++j;
                }
                spec += std::string(compound.substr(start, j - start));
            }
            if (!pseudo_matches(spec, node)) return false;
            i = j;
            continue;
        }
        if (c == '*') {
            ++i;
            continue;
        }
        if (std::isalnum(static_cast<unsigned char>(c)) || c == '_' || c == '-') {
            std::size_t j = i;
            while (j < compound.size() &&
                   (std::isalnum(static_cast<unsigned char>(compound[j])) ||
                    compound[j] == '_' || compound[j] == '-')) {
                ++j;
            }
            const std::string tag = lower_ascii(compound.substr(i, j - i));
            if (node.tag != tag) return false;
            i = j;
            continue;
        }
        ++i;
    }
    return true;
}

bool attr_selector_matches(std::string_view payload, const Node& node) {
    const std::size_t first = payload.find('\x1f');
    if (first == std::string_view::npos) return false;
    const std::size_t second = payload.find('\x1f', first + 1);
    if (second == std::string_view::npos) return false;
    const std::string name(payload.substr(0, first));
    const std::string op(payload.substr(first + 1, second - first - 1));
    const std::string want(payload.substr(second + 1));

    bool present = false;
    std::string actual;
    for (const auto& [key, value] : node.attrs) {
        if (key == name) {
            present = true;
            actual = lower_ascii(value);
            break;
        }
    }
    if (op.empty()) return present;
    if (!present) return false;

    if (op == "=") return actual == want;
    if (op == "*=") return actual.find(want) != std::string::npos;
    if (op == "^=") return actual.rfind(want, 0) == 0;
    if (op == "$=") return actual.size() >= want.size() &&
                               actual.compare(actual.size() - want.size(), want.size(), want) == 0;
    if (op == "~=") {
        std::size_t start = 0;
        while (start <= actual.size()) {
            const std::size_t end = actual.find(' ', start);
            const std::string token = actual.substr(
                start, end == std::string::npos ? std::string::npos : end - start);
            if (token == want) return true;
            if (end == std::string::npos) break;
            start = end + 1;
        }
        return false;
    }
    if (op == "|=") return actual == want ||
                            (actual.size() > want.size() && actual.compare(0, want.size(), want) == 0 &&
                             actual[want.size()] == '-');
    return false;
}

bool compound_matches(const SelectorPart& part, const Node& node) {
    for (const auto& [kind, name] : part.tokens) {
        if (kind == "[") {
            if (!attr_selector_matches(name, node)) return false;
        } else if (kind == "#") {
            if (node.attr("id") != name) return false;
        } else if (kind == ".") {
            bool found = false;
            for (const std::string& cls : node.classes()) {
                if (cls == name) {
                    found = true;
                    break;
                }
            }
            if (!found) return false;
        } else if (kind == ":") {
            if (!pseudo_matches(name, node)) return false;
        } else if (kind == "*") {
            continue;
        } else if (node.tag != name) {
            return false;
        }
    }
    return true;
}

const Node* parent_element(const Node& node) {
    if (node.parent == nullptr || node.parent->tag == "#root") return nullptr;
    return node.parent;
}

const Node* previous_element(const Node& node) {
    if (node.parent == nullptr) return nullptr;
    const Node* previous = nullptr;
    for (const auto& sibling : node.parent->children) {
        if (sibling.get() == &node) break;
        if (sibling->tag != "#text") previous = sibling.get();
    }
    return previous;
}

bool matches_from(const std::vector<SelectorPart>& chain, std::size_t index,
                  const Node& node) {
    if (!compound_matches(chain[index], node)) return false;
    if (index == 0) return true;

    const char combinator = chain[index].combinator;
    if (combinator == '>') {
        const Node* parent = parent_element(node);
        return parent != nullptr && matches_from(chain, index - 1, *parent);
    }
    if (combinator == '+') {
        const Node* previous = previous_element(node);
        return previous != nullptr && matches_from(chain, index - 1, *previous);
    }
    if (combinator == '~') {
        for (const Node* previous = previous_element(node); previous != nullptr;
             previous = previous_element(*previous)) {
            if (matches_from(chain, index - 1, *previous)) return true;
        }
        return false;
    }
    for (const Node* ancestor = parent_element(node); ancestor != nullptr;
         ancestor = parent_element(*ancestor)) {
        if (matches_from(chain, index - 1, *ancestor)) return true;
    }
    return false;
}

bool chain_matches(const std::vector<SelectorPart>& chain, const Node& node) {
    return !chain.empty() && matches_from(chain, chain.size() - 1, node);
}

// ── normalization ──────────────────────────────────────────────────────────

std::optional<Val> normalize(std::string_view prop, std::string_view raw,
                             const Registry& registry, Report& report) {
    std::string value = trim(raw);
    if (value.empty()) return std::nullopt;

    // letter-spacing in em is relative to this element's font-size, which is
    // only known after the cascade. Keep the factor for the post-pass.
    if (prop == "letter-spacing") {
        const std::string lowered = lower_ascii(value);
        if (lowered.size() > 2 && lowered.compare(lowered.size() - 2, 2, "em") == 0 &&
            (lowered.size() < 3 ||
             lowered.compare(lowered.size() - 3, 3, "rem") != 0)) {
            try {
                Val out;
                out.kind = Val::Kind::Keyword;
                out.keyword = "em";
                out.number = std::stof(value.substr(0, value.size() - 2));
                return out;
            } catch (...) {
                return std::nullopt;
            }
        }
    }

    // BamboUI always lays out border-box, so that value needs no call.
    if (prop == "box-sizing") {
        if (lower_ascii(value) == "border-box") {
            Val out;
            out.kind = Val::Kind::Keyword;
            out.keyword = "border-box";
            return out;
        }
        report.gap(prop, "content-box layout is not modelled");
        return std::nullopt;
    }

    const PropEntry* entry = registry.prop(prop);
    if (entry == nullptr) {
        report.gap(prop, "property not in the registry yet");
        return std::nullopt;
    }

    if ((prop == "letter-spacing" || prop == "line-height") && value == "normal") {
        value = (prop == "letter-spacing") ? "0" : "1.4";
    }

    const std::string& type = entry->type;

    // line-height accepts a multiplier (1.4), an absolute length (24px) and a
    // percentage (150%). BamboUI's leading() is a multiplier only, so the
    // absolute forms are kept typed here and folded against the font size once
    // the cascade knows it.
    if (prop == "line-height") {
        const auto length = parse_length(value);
        if (!length) {
            report.gap(prop, "unsupported line-height");
            return std::nullopt;
        }
        Val out;
        if (length->unit == "%") {
            out.kind = Val::Kind::Percent;
            out.number = length->value;
        } else if (length->unit == "num") {
            out.kind = Val::Kind::Number;
            out.number = length->value;
        } else {
            out.kind = Val::Kind::Px;
            out.number = length->value;
        }
        return out;
    }

    if (type == "color") {
        const auto color = parse_color(value);
        if (!color) {
            report.gap(prop, "unparsed color");
            return std::nullopt;
        }
        Val out;
        out.kind = Val::Kind::Color;
        out.color = *color;
        return out;
    }

    if (type == "length_px") {
        // auto is a valid keyword for the box edges; the emitter turns it into
        // cross-axis placement instead of a number.
        if (value == "auto" && (prop == "margin-top" || prop == "margin-right" ||
                                prop == "margin-bottom" || prop == "margin-left")) {
            Val out;
            out.kind = Val::Kind::Keyword;
            out.keyword = "auto";
            return out;
        }
        const auto length = parse_length(value);
        if (!length) {
            report.gap(prop, "length has no px equivalent (viewport units)");
            return std::nullopt;
        }
        if (length->unit == "%") {
            // A relative font-size resolves against the parent, which the
            // cascade knows; other percentages have no px at port time.
            if (prop == "font-size") {
                Val out;
                out.kind = Val::Kind::Percent;
                out.number = length->value;
                return out;
            }
            if (prop == "margin-left" || prop == "margin-right") {
                // Flex-row offsets are percentages. Keep the number so the
                // pipeline can turn it into a spacer; the emitter ignores it.
                Val out;
                out.kind = Val::Kind::Keyword;
                out.keyword = "percent";
                out.number = length->value;
                return out;
            }
            if (prop.find("radius") != std::string::npos) {
                // 50% is a circle/pill. BamboUI radii are px; a large radius
                // clamps to the half-size, which is the same silhouette.
                Val out;
                out.kind = Val::Kind::Px;
                out.number = length->value >= 50.0f ? 9999.0f
                                                    : length->value * 2.0f;
                return out;
            }
            report.gap(prop, "percent has no px equivalent at port time");
            return std::nullopt;
        }
        // CSS allows a unitless zero; anything else unitless is ambiguous.
        if (length->unit == "num" && length->value != 0.0f && prop != "border-width") {
            report.gap(prop, "unitless value needs a px unit");
            return std::nullopt;
        }
        const std::string lowered = lower_ascii(value);
        if (lowered.size() > 2 &&
            (lowered.compare(lowered.size() - 3, 3, "rem") == 0 ||
             lowered.compare(lowered.size() - 2, 2, "em") == 0)) {
            report.note("rem/em converted at a " + format_float(root_font_px()) +
                        "px root: " + value);
        }
        Val out;
        out.kind = Val::Kind::Px;
        out.number = length->value;
        return out;
    }

    if (type == "length") {
        if (value == "auto") {
            Val out;
            out.kind = Val::Kind::Keyword;
            out.keyword = "auto";
            return out;
        }
        const auto length = parse_length(value);
        if (!length) {
            report.gap(prop, "unsupported length");
            return std::nullopt;
        }
        Val out;
        if (length->unit == "%") {
            out.kind = Val::Kind::Percent;
        } else {
            out.kind = Val::Kind::Px;
        }
        out.number = length->value;
        return out;
    }

    if (type == "number") {
        try {
            Val out;
            out.kind = Val::Kind::Number;
            out.number = std::stof(value);
            return out;
        } catch (...) {
            report.gap(prop, "not a number");
            return std::nullopt;
        }
    }

    Val out;
    out.kind = Val::Kind::Keyword;
    out.keyword = lower_ascii(value);
    return out;
}

// ── custom properties ──────────────────────────────────────────────────────

using VarMap = std::map<std::string, std::string, std::less<>>;

// Replaces var(--name[, fallback]) until none is left. An undefined name with
// no fallback makes the whole declaration invalid, which is what the browser
// does too (the property is simply not set).
std::optional<std::string> resolve_vars(std::string_view value, const VarMap& vars,
                                        int depth = 0) {
    if (depth > 8) return std::nullopt;
    const std::size_t at = value.find("var(");
    if (at == std::string_view::npos) return std::string(value);

    int level = 1;  // we are inside the '(' of var(
    std::size_t end = at + 4;
    for (; end < value.size(); ++end) {
        if (value[end] == '(') ++level;
        else if (value[end] == ')') {
            --level;
            if (level == 0) break;
        }
    }
    if (end >= value.size()) return std::nullopt;

    const std::string inner(value.substr(at + 4, end - at - 4));
    std::string name;
    std::string fallback;
    bool has_fallback = false;
    {
        int nested = 0;
        std::size_t comma = std::string::npos;
        for (std::size_t i = 0; i < inner.size(); ++i) {
            const char c = inner[i];
            if (c == '(') ++nested;
            else if (c == ')') --nested;
            else if (c == ',' && nested == 0) {
                comma = i;
                break;
            }
        }
        if (comma == std::string::npos) {
            name = trim(inner);
        } else {
            name = trim(std::string_view(inner).substr(0, comma));
            fallback = trim(std::string_view(inner).substr(comma + 1));
            has_fallback = true;
        }
    }

    std::string replacement;
    if (const auto it = vars.find(name); it != vars.end()) {
        replacement = it->second;
    } else if (has_fallback) {
        const auto resolved = resolve_vars(fallback, vars, depth + 1);
        if (!resolved) return std::nullopt;
        replacement = *resolved;
    } else {
        return std::nullopt;
    }

    std::string out(value.substr(0, at));
    out += replacement;
    out += value.substr(end + 1);
    return resolve_vars(out, vars, depth + 1);
}

// Evaluates nested math functions from the innermost outwards. Custom
// properties often carry clamp()/calc(), and a column width is a calc() whose
// gap term is a clamp(); the outer calc cannot parse the inner one.
std::string resolve_math_functions(std::string text, int depth = 0) {
    if (depth > 8) return text;
    static const char* kNames[] = {"clamp(", "calc(", "min(", "max("};
    std::size_t best = std::string::npos;
    for (const char* name : kNames) {
        const std::size_t at = text.rfind(name);
        if (at != std::string::npos && (best == std::string::npos || at > best)) {
            best = at;
        }
    }
    if (best == std::string::npos) return text;
    const std::size_t open = text.find('(', best);
    if (open == std::string::npos) return text;
    int nesting = 0;
    std::size_t close = std::string::npos;
    for (std::size_t i = open; i < text.size(); ++i) {
        if (text[i] == '(') ++nesting;
        else if (text[i] == ')') {
            --nesting;
            if (nesting == 0) {
                close = i;
                break;
            }
        }
    }
    if (close == std::string::npos) return text;
    const std::string token = text.substr(best, close - best + 1);
    const auto value = evaluate_calc(token);
    if (!value) return text;
    text.replace(best, token.size(), *value);
    return resolve_math_functions(std::move(text), depth + 1);
}

// var() first, then calc() when the property accepts one.
std::optional<std::string> resolve_value(std::string_view raw, const VarMap& vars,
                                         std::string_view prop, Report& report) {
    const auto expanded = resolve_vars(raw, vars);
    if (!expanded) {
        report.gap(prop, "var() with no definition and no fallback");
        return std::nullopt;
    }
    // Resolve nested clamp()/calc() (column widths use a clamp gap inside a
    // calc) from the inside out before converting the outer expression.
    std::string resolved = resolve_math_functions(*expanded);
    const std::string lowered = lower_ascii(trim(resolved));
    if (lowered.rfind("calc(", 0) == 0 || lowered.rfind("clamp(", 0) == 0 ||
        lowered.rfind("min(", 0) == 0 || lowered.rfind("max(", 0) == 0) {
        const auto calc = evaluate_calc(resolved);
        if (!calc) {
            report.gap(prop, "calc()/clamp() mixes units that a static port cannot resolve");
            return std::nullopt;
        }
        return *calc;
    }
    return resolved;
}

} // namespace

// ── media ──────────────────────────────────────────────────────────────────

MediaVerdict media_verdict(std::string_view media) {
    std::string query = lower_ascii(trim(media));
    if (query.empty()) return MediaVerdict::Apply;
    if (query.rfind("@media", 0) == 0) query = trim(query.substr(6));
    if (query.empty()) return MediaVerdict::Apply;

    const Viewport target = viewport();

    // One condition such as `(min-width: 992px)` or `screen`.
    const auto condition_matches = [&](const std::string& raw) -> bool {
        std::string text = trim(raw);
        if (text.empty()) return true;
        if (text.front() != '(') {
            // Media type: screen/all apply, print/speech do not. `only` is a
            // legacy modifier and changes nothing.
            if (text == "only") return true;
            return text == "all" || text == "screen";
        }
        if (text.back() != ')') return false;
        text = trim(text.substr(1, text.size() - 2));

        const std::size_t colon = text.find(':');
        const std::string name = trim(colon == std::string::npos ? text : text.substr(0, colon));
        std::string value =
            colon == std::string::npos ? std::string() : trim(text.substr(colon + 1));

        const auto px = [](std::string v) -> float {
            v = trim(v);
            if (v.size() > 2 && v.compare(v.size() - 2, 2, "px") == 0) v.resize(v.size() - 2);
            try {
                return std::stof(v);
            } catch (...) {
                return 0.0f;
            }
        };

        if (name == "min-width") return target.width >= px(value);
        if (name == "max-width") return target.width <= px(value);
        if (name == "width") return std::abs(target.width - px(value)) < 0.5f;
        if (name == "min-height") return target.height >= px(value);
        if (name == "max-height") return target.height <= px(value);
        if (name == "height") return std::abs(target.height - px(value)) < 0.5f;
        if (name == "orientation") {
            return value == (target.width >= target.height ? "landscape" : "portrait");
        }
        if (name == "prefers-color-scheme") return value == "dark";
        if (name == "prefers-reduced-motion") return value != "reduce";
        if (name == "hover" || name == "any-hover") return value == "hover";
        if (name == "pointer" || name == "any-pointer") return value == "fine";
        // Unknown feature: assume it does not match rather than applying a
        // rule whose condition we cannot check.
        return false;
    };

    for (const std::string& piece : split_top_level(query, ',')) {
        std::string part = trim(piece);
        if (part.empty()) return MediaVerdict::Apply;

        bool negate = false;
        if (part.rfind("not ", 0) == 0) {
            negate = true;
            part = trim(part.substr(4));
        }

        // Split on top-level `and`, keeping parenthesized groups intact.
        std::vector<std::string> conditions;
        std::string current;
        int depth = 0;
        for (std::size_t i = 0; i < part.size(); ++i) {
            const char c = part[i];
            if (c == '(') ++depth;
            if (c == ')' && depth > 0) --depth;
            if (depth == 0 && c == ' ' && i + 4 < part.size() &&
                part.compare(i + 1, 3, "and") == 0 &&
                (i + 4 == part.size() || part[i + 4] == ' ')) {
                conditions.push_back(trim(current));
                current.clear();
                i += 4;
                continue;
            }
            current += c;
        }
        if (!trim(current).empty()) conditions.push_back(trim(current));

        bool matches = true;
        for (const std::string& condition : conditions) {
            if (!condition_matches(condition)) {
                matches = false;
                break;
            }
        }
        if (negate) matches = !matches;
        if (matches) return MediaVerdict::Apply;
    }
    return MediaVerdict::Skip;
}

namespace {
Viewport& viewport_state() {
    static Viewport value;
    return value;
}
} // namespace

void set_viewport(float width, float height) {
    viewport_state().width = width > 0.0f ? width : 1280.0f;
    viewport_state().height = height > 0.0f ? height : 800.0f;
    set_viewport_px(viewport_state().width, viewport_state().height);
}

Viewport viewport() {
    return viewport_state();
}

namespace {

bool targets_root(const Rule& rule) {
    if (rule.chain.size() != 1 || rule.chain[0].tokens.size() != 1) return false;
    const auto& [kind, name] = rule.chain[0].tokens[0];
    return (kind.empty() && name == "html") || (kind == ":" && name == "root");
}

} // namespace

float detect_root_font(const std::vector<Rule>& rules) {
    float size = 16.0f;
    for (const Rule& rule : rules) {
        if (media_verdict(rule.media) != MediaVerdict::Apply) continue;
        if (!rule.state.empty()) continue;
        if (!targets_root(rule)) continue;
        for (const Declaration& declaration : rule.declarations) {
            if (!declaration.state.empty() || declaration.prop != "font-size") continue;
            if (const auto length = parse_length(declaration.value)) {
                if (length->unit == "px") size = length->value;
                else if (length->unit == "%") size = 16.0f * length->value / 100.0f;
            }
        }
    }
    return size;
}

// ── cascade ────────────────────────────────────────────────────────────────

StyleMap resolve_styles(const Node& node, const StyleMap& parent_styles,
                        const std::vector<Rule>& rules, const Registry& registry,
                        Report& report, StyleMap* hover_styles) {
    std::vector<const Rule*> matched;
    for (const Rule& rule : rules) {
        if (!rule.media.empty()) {
            switch (media_verdict(rule.media)) {
                case MediaVerdict::Apply:
                    break;
                case MediaVerdict::Skip:
                    continue;
                case MediaVerdict::Unknown:
                    // A size/feature media rule has no breakpoint to switch on,
                    // so applying it would be wrong: report it and keep the base.
                    report.note("@media rules skipped (no breakpoints in BamboUI): " +
                                rule.media);
                    continue;
            }
        }
        if (chain_matches(rule.chain, node)) matched.push_back(&rule);
    }
    std::stable_sort(matched.begin(), matched.end(), [](const Rule* a, const Rule* b) {
        if (a->specificity != b->specificity) return a->specificity < b->specificity;
        return a->order < b->order;
    });

    std::map<std::string, std::string, std::less<>> merged;
    std::map<std::string, std::string, std::less<>> important;
    std::map<std::string, std::map<std::string, std::string, std::less<>>, std::less<>> state_raw;

    // Custom properties first: they are declarations too, and everything after
    // them may reference them. Inherited ones come from the parent, then the
    // element's own cascade in source order, then the !important ones.
    VarMap vars;
    for (const auto& [prop, value] : parent_styles) {
        if (prop.rfind("--", 0) == 0 && value.kind == Val::Kind::Keyword) {
            vars[prop] = value.keyword;
        }
    }
    const auto collect_vars = [&vars](const Declaration& declaration,
                                     bool only_important) {
        if (declaration.prop.rfind("--", 0) != 0) return;
        if (declaration.important != only_important) return;
        vars[declaration.prop] = declaration.value;
    };
    for (const Rule* rule : matched) {
        for (const Declaration& declaration : rule->declarations) collect_vars(declaration, false);
    }
    const std::string& inline_style = node.attr("style");
    std::vector<Declaration> inline_declarations;
    if (!inline_style.empty()) {
        inline_declarations = parse_declarations(inline_style);
        for (const Declaration& declaration : inline_declarations) collect_vars(declaration, false);
    }
    for (const Rule* rule : matched) {
        for (const Declaration& declaration : rule->declarations) collect_vars(declaration, true);
    }
    for (const Declaration& declaration : inline_declarations) collect_vars(declaration, true);

    // Then every declaration, with var() already substituted: a shorthand like
    // `background: var(--accent)` has to see the value before it expands.
    const auto apply = [&](const Declaration& declaration) {
        if (declaration.prop.rfind("--", 0) == 0) return;  // collected above
        const auto resolved = resolve_vars(declaration.value, vars);
        if (!resolved) {
            report.gap(declaration.prop, "var() with no definition and no fallback");
            return;
        }
        if (!declaration.state.empty()) {
            report.state(declaration.state);
            for (const auto& [leaf, value] :
                 expand_declaration(declaration.prop, *resolved, report)) {
                state_raw[declaration.state][leaf] = value;
            }
            return;
        }
        auto& target = declaration.important ? important : merged;
        for (const auto& [leaf, value] :
             expand_declaration(declaration.prop, *resolved, report)) {
            target[leaf] = value;
        }
    };

    for (const Rule* rule : matched) {
        for (const Declaration& declaration : rule->declarations) apply(declaration);
    }
    for (const Declaration& declaration : inline_declarations) apply(declaration);

    for (const auto& [prop, value] : important) merged[prop] = value;

    StyleMap styles;
    for (const auto& [prop, raw] : merged) {
        if (prop.rfind("--", 0) == 0) continue;  // custom properties are not painted
        // Vendor prefixes and IE star/underscore hacks are not part of the
        // target platform; they would only add noise to the gap report.
        if (!prop.empty() && (prop.front() == '-' || prop.front() == '*' || prop.front() == '_')) {
            report.note("ignored vendor/legacy property: " + prop);
            continue;
        }
        const PropEntry* entry = registry.prop(prop);
        if (entry == nullptr) {
            report.gap(prop, "property not in the registry yet");
            continue;
        }
        if (!entry->element_gap.empty()) {
            report.gap(prop, entry->element_gap);
            continue;
        }
        if (entry->method.empty() && entry->special.empty()) {
            report.gap(prop, "no Element mapping");
            continue;
        }
        const auto resolved = resolve_value(raw, vars, prop, report);
        if (!resolved) continue;

        // CSS-wide keywords are resolved against the cascade, not against the
        // property's own parser. `* { box-sizing: inherit }` is the classic
        // reset, so inherit must copy the parent's computed value instead of
        // being read as the literal word.
        const std::string wide = lower_ascii(trim(*resolved));
        if (wide == "inherit") {
            const auto parent = parent_styles.find(prop);
            if (parent != parent_styles.end()) styles[prop] = parent->second;
            continue;
        }
        if (wide == "initial" || wide == "unset" || wide == "revert" ||
            wide == "revert-layer") {
            report.gap(prop, "CSS-wide keyword '" + wide + "' is not modelled");
            continue;
        }

        // visibility has no BamboUI equivalent, but hiding is the point: a
        // hidden popover or menu must not paint stacked over the page. Keeping
        // the layout and dropping the paint is what opacity 0 does.
        if (prop == "visibility") {
            if (wide == "hidden" || wide == "collapse") {
                Val hidden;
                hidden.kind = Val::Kind::Number;
                hidden.number = 0.0f;
                styles["opacity"] = hidden;
            }
            continue;
        }

        if (auto value = normalize(prop, *resolved, registry, report)) {
            bool lost = false;
            if (entry->type == "enum" &&
                registry.map_value(prop, value->keyword, false).empty()) {
                report.gap(prop, "value '" + value->keyword + "' has no BamboUI equivalent");
                lost = true;
            }
            styles[prop] = std::move(*value);
            if (!lost) {
                const std::string target = !entry->method.empty()
                                               ? "Element::" + entry->method
                                               : "Element::" + entry->special;
                report.mapped(prop, target);
            }
        }
    }

    if (hover_styles != nullptr) {
        const auto hover = state_raw.find("hover");
        if (hover != state_raw.end()) {
            for (const auto& [prop, raw] : hover->second) {
                const auto resolved = resolve_value(raw, vars, prop, report);
                if (!resolved) continue;
                if (auto value = normalize(prop, *resolved, registry, report)) {
                    (*hover_styles)[prop] = std::move(*value);
                }
            }
        }
    }

    // A relative font-size resolves against the parent font, then behaves as
    // a fixed px value for everything below it.
    if (const auto font_size = styles.find("font-size");
        font_size != styles.end() && font_size->second.kind == Val::Kind::Percent) {
        const auto parent = parent_styles.find("font-size");
        const float base = (parent != parent_styles.end() &&
                            parent->second.kind == Val::Kind::Px)
                               ? parent->second.number
                               : root_font_px();
        font_size->second.kind = Val::Kind::Px;
        font_size->second.number = base * font_size->second.number / 100.0f;
    }

    // em letter-spacing uses the element's own resolved font size (Wise's
    // display headings rely on -0.03em to fit two lines).
    if (const auto spacing = styles.find("letter-spacing");
        spacing != styles.end() && spacing->second.kind == Val::Kind::Keyword &&
        spacing->second.keyword == "em") {
        float size = 15.0f;
        if (const auto font_size = styles.find("font-size");
            font_size != styles.end() && font_size->second.kind == Val::Kind::Px &&
            font_size->second.number > 0.0f) {
            size = font_size->second.number;
        } else if (const auto parent = parent_styles.find("font-size");
                   parent != parent_styles.end() && parent->second.kind == Val::Kind::Px &&
                   parent->second.number > 0.0f) {
            size = parent->second.number;
        }
        spacing->second.kind = Val::Kind::Px;
        spacing->second.number *= size;
    }

    for (const auto& [prop, value] : parent_styles) {
        if (registry.inheritable(prop) && styles.find(prop) == styles.end()) {
            styles[prop] = value;
        }
    }

    // line-height: an absolute length (or a percentage) becomes the multiplier
    // BamboUI expects, against the font size the cascade just resolved. This
    // runs after inheritance, so a node without its own font-size still uses
    // the size it inherits.
    if (const auto line_height = styles.find("line-height"); line_height != styles.end()) {
        const auto font_size = styles.find("font-size");
        const float size = (font_size != styles.end() && font_size->second.kind == Val::Kind::Px &&
                            font_size->second.number > 0.0f)
                               ? font_size->second.number
                               : 15.0f;
        if (line_height->second.kind == Val::Kind::Percent) {
            line_height->second.kind = Val::Kind::Number;
            line_height->second.number /= 100.0f;
        } else if (line_height->second.kind == Val::Kind::Px) {
            line_height->second.kind = Val::Kind::Number;
            line_height->second.number /= size;
        }
    }

    // Custom properties stay in the computed style so children inherit them.
    for (const auto& [prop, value] : vars) {
        Val out;
        out.kind = Val::Kind::Keyword;
        out.keyword = value;
        styles[prop] = std::move(out);
    }
    return styles;
}

} // namespace bamboo::port
