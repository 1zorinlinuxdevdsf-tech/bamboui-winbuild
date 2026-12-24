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
