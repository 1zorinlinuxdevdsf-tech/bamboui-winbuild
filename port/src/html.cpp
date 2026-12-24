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

#include <bamboo/port/html.hpp>

#include <bamboo/port/registry.hpp>

#include <cctype>
#include <cstdint>
#include <cstdlib>

namespace bamboo::port {
namespace {

const std::string kEmpty;

bool is_space(char c) {
    return c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == '\f';
}

std::string lower_ascii(std::string_view text) {
    std::string out(text);
    for (char& c : out) {
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    }
    return out;
}

void append_utf8(std::string& out, uint32_t codepoint) {
    if (codepoint <= 0x7F) {
        out += char(codepoint);
    } else if (codepoint <= 0x7FF) {
        out += char(0xC0 | (codepoint >> 6));
        out += char(0x80 | (codepoint & 0x3F));
    } else if (codepoint <= 0xFFFF) {
        out += char(0xE0 | (codepoint >> 12));
        out += char(0x80 | ((codepoint >> 6) & 0x3F));
        out += char(0x80 | (codepoint & 0x3F));
    } else if (codepoint <= 0x10FFFF) {
        out += char(0xF0 | (codepoint >> 18));
        out += char(0x80 | ((codepoint >> 12) & 0x3F));
        out += char(0x80 | ((codepoint >> 6) & 0x3F));
        out += char(0x80 | (codepoint & 0x3F));
    }
}

// Named entities come from the registry (data); numeric ones decode to real
// UTF-8, so `&#8226;` is a bullet and not a byte below 128.
std::string decode_entities(std::string_view text, const Registry& registry) {
    std::string out;
    out.reserve(text.size());
    std::size_t i = 0;
    while (i < text.size()) {
        if (text[i] != '&') {
            out += text[i++];
            continue;
        }
        const std::size_t end = text.find(';', i + 1);
        if (end == std::string_view::npos || end - i > 32) {
            out += text[i++];
            continue;
        }
        const std::string name(text.substr(i + 1, end - i - 1));
        bool decoded = false;
        if (!name.empty() && name.front() == '#') {
            const bool hex = name.size() > 1 && (name[1] == 'x' || name[1] == 'X');
            const char* start = name.c_str() + (hex ? 2 : 1);
            char* stop = nullptr;
            const long code = std::strtol(start, &stop, hex ? 16 : 10);
            if (stop != start && code > 0 && code <= 0x10FFFF) {
                append_utf8(out, uint32_t(code));
                decoded = true;
            }
        } else if (const std::string_view value = registry.entity(name); !value.empty()) {
            out += value;
            decoded = true;
        }
        if (!decoded) out += text.substr(i, end - i + 1);
        i = end + 1;
    }
    return out;
}

std::string parse_attr_name(std::string_view text, std::size_t& i) {
    const std::size_t start = i;
    while (i < text.size() && !is_space(text[i]) && text[i] != '=' && text[i] != '/' &&
           text[i] != '>') {
        ++i;
    }
    return lower_ascii(text.substr(start, i - start));
}

std::string parse_attr_value(std::string_view text, std::size_t& i, const Registry& registry) {
    if (i >= text.size() || text[i] != '=') return {};
    ++i;
    while (i < text.size() && is_space(text[i])) ++i;
    if (i >= text.size()) return {};
    if (text[i] == '"' || text[i] == '\'') {
        const char quote = text[i++];
        const std::size_t start = i;
        while (i < text.size() && text[i] != quote) ++i;
        const std::string value = decode_entities(text.substr(start, i - start), registry);
        if (i < text.size()) ++i;
        return value;
    }
    const std::size_t start = i;
    while (i < text.size() && !is_space(text[i]) && text[i] != '>') ++i;
    return decode_entities(text.substr(start, i - start), registry);
}

std::size_t find_tag_end(std::string_view text, std::size_t start) {
    char quote = 0;
    for (std::size_t i = start; i < text.size(); ++i) {
        const char c = text[i];
        if (quote) {
            if (c == quote) quote = 0;
            continue;
        }
        if (c == '"' || c == '\'') {
            quote = c;
            continue;
        }
        if (c == '>') return i;
    }
    return std::string_view::npos;
}

} // namespace

const std::string& Node::attr(std::string_view name) const {
    for (const auto& [key, value] : attrs) {
        if (key == name) return value;
    }
    return kEmpty;
}

std::string Node::attr_or(std::string_view name, std::string fallback) const {
    for (const auto& [key, value] : attrs) {
        if (key == name) return value;
    }
    return fallback;
}

std::vector<std::string> Node::classes() const {
    std::vector<std::string> out;
    const std::string& raw = attr("class");
    std::string current;
    for (char c : raw) {
        if (is_space(c)) {
            if (!current.empty()) {
                out.push_back(current);
                current.clear();
            }
        } else {
            current += c;
        }
    }
    if (!current.empty()) out.push_back(current);
    return out;
}

std::string collapse_whitespace(std::string_view text) {
    std::string out;
    out.reserve(text.size());
    bool pending_space = false;
    for (char c : text) {
        if (is_space(c)) {
            pending_space = true;
            continue;
        }
        if (pending_space) out += ' ';
        pending_space = false;
        out += c;
    }
    // Inter-element whitespace is a real space in CSS (`a <b>c</b>` reads as
    // "a c"). It is kept here and dropped later when the sibling on that side
    // is not inline-level.
    if (pending_space) out += ' ';
    return out;
}

HtmlDocument parse_html(std::string_view text, const Registry& registry) {
    HtmlDocument document;
    document.root = std::make_unique<Node>();
    document.root->tag = "#root";

    std::vector<Node*> stack{document.root.get()};
    std::size_t i = 0;

    const auto append_text = [&](std::string_view raw) {
        std::string value = decode_entities(raw, registry);
        if (value.empty()) return;
        auto node = std::make_unique<Node>();
        node->tag = "#text";
        node->text = std::move(value);
        node->parent = stack.back();
        stack.back()->children.push_back(std::move(node));
    };

    while (i < text.size()) {
        if (text[i] != '<') {
            const std::size_t next = text.find('<', i);
            append_text(text.substr(i, next == std::string_view::npos ? text.size() - i
                                                                     : next - i));
            if (next == std::string_view::npos) break;
            i = next;
            continue;
        }

        if (text.compare(i, 4, "<!--") == 0) {
            const std::size_t end = text.find("-->", i + 4);
            i = (end == std::string_view::npos) ? text.size() : end + 3;
            continue;
        }
        if (text.compare(i, 2, "<!") == 0 || text.compare(i, 2, "<?") == 0) {
            const std::size_t end = text.find('>', i);
            i = (end == std::string_view::npos) ? text.size() : end + 1;
            continue;
        }
        if (text.compare(i, 2, "</") == 0) {
            const std::size_t end = text.find('>', i);
            if (end == std::string_view::npos) break;
            const std::string name = lower_ascii(text.substr(i + 2, end - i - 2));
            for (std::size_t k = stack.size(); k-- > 1;) {
                if (stack[k]->tag == name) {
                    stack.resize(k);
                    break;
                }
            }
            i = end + 1;
            continue;
        }

        const std::size_t end = find_tag_end(text, i + 1);
        if (end == std::string_view::npos) break;
        std::string inner(text.substr(i + 1, end - i - 1));
        bool self_closing = false;
        while (!inner.empty() && is_space(inner.back())) inner.pop_back();
        if (!inner.empty() && inner.back() == '/') {
            self_closing = true;
            inner.pop_back();
        }

        std::size_t cursor = 0;
        while (cursor < inner.size() && is_space(inner[cursor])) ++cursor;
        const std::size_t name_start = cursor;
        while (cursor < inner.size() && !is_space(inner[cursor]) && inner[cursor] != '/') {
            ++cursor;
        }
        const std::string tag =
            lower_ascii(std::string_view(inner).substr(name_start, cursor - name_start));

        auto node = std::make_unique<Node>();
        node->tag = tag;
        node->parent = stack.back();

        while (cursor < inner.size()) {
            while (cursor < inner.size() && is_space(inner[cursor])) ++cursor;
            if (cursor >= inner.size()) break;
            const std::string name = parse_attr_name(inner, cursor);
            if (name.empty()) {
                ++cursor;
                continue;
            }
            std::string value = parse_attr_value(inner, cursor, registry);
            node->attrs.emplace_back(name, std::move(value));
        }

        Node* raw_node = node.get();
        const bool raw_text = registry.is_raw_text(tag);
        stack.back()->children.push_back(std::move(node));
        i = end + 1;

        if (tag == "link" && raw_node->attr_or("rel", "") == "stylesheet" &&
            !raw_node->attr("href").empty()) {
            document.links.push_back(raw_node->attr("href"));
        }

        if (raw_text) {
            const std::string closing = "</" + tag;
            const std::size_t close = text.find(closing, i);
            const std::size_t body_end =
                (close == std::string_view::npos) ? text.size() : close;
            const std::string body(text.substr(i, body_end - i));
            if (tag == "style") {
                document.styles.push_back(body);
            }
            if (close != std::string_view::npos) {
                const std::size_t gt = text.find('>', close);
                i = (gt == std::string_view::npos) ? text.size() : gt + 1;
            } else {
                i = text.size();
            }
            continue;
        }

        if (self_closing || registry.is_void(tag)) continue;
        stack.push_back(raw_node);
    }

    return document;
}

std::string text_of(const Node& node) {
    std::string pieces;
    std::vector<const Node*> stack;
    stack.push_back(&node);
    while (!stack.empty()) {
        const Node* current = stack.back();
        stack.pop_back();
        if (current->tag == "#text") {
            pieces += current->text;
            pieces += ' ';
            continue;
        }
        for (const auto& child : current->children) {
            stack.push_back(child.get());
        }
    }
    return collapse_whitespace(pieces);
}

} // namespace bamboo::port
