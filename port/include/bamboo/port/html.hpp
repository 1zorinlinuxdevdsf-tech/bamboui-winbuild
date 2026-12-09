#pragma once
// HTML front-end: a document -> a node tree plus collected stylesheets.
//
// Tolerant by design: unclosed tags are closed at the end of their parent, and
// unknown tags are kept as plain containers so a port never fails because the
// markup was sloppy.
//
// What a tag means (void, raw text, entities) comes from the equivalence
// registry, never from a list in this file.

#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace bamboo::port {

class Registry;

struct Node {
    std::string tag;   // "#root" document, "#text" text run, otherwise the tag name
    std::string text;  // only for "#text"
    std::vector<std::pair<std::string, std::string>> attrs;
    std::vector<std::unique_ptr<Node>> children;
    Node* parent = nullptr;

    [[nodiscard]] const std::string& attr(std::string_view name) const;
    [[nodiscard]] std::string attr_or(std::string_view name, std::string fallback) const;
    [[nodiscard]] std::vector<std::string> classes() const;
};

struct HtmlDocument {
    std::unique_ptr<Node> root;
    std::vector<std::string> styles;  // inline <style> blocks
    std::vector<std::string> links;   // external stylesheet hrefs
};

HtmlDocument parse_html(std::string_view text, const Registry& registry);

// Concatenated descendant text with whitespace collapsed.
std::string text_of(const Node& node);

std::string collapse_whitespace(std::string_view text);

} // namespace bamboo::port
