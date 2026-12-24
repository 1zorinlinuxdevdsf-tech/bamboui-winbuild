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
// Intermediate representation: the one shape both directions of the port
// agree on. Styles are stored as canonical CSS property names with typed
// values; the emitter decides which mutator each canonical entry becomes.

#include <cstdint>
#include <map>
#include <string>
#include <utility>
#include <vector>

namespace bamboo::port {

// Synthetic node tags the pipeline builds. They never come from HTML: they
// are the IR's own vocabulary, so they live here instead of as string
// literals scattered through the pipeline and the emitter.
inline constexpr const char* kTextTag = "#text";
inline constexpr const char* kDocumentTag = "#document";
inline constexpr const char* kInlineRunTag = "#inline-run";
inline constexpr const char* kSpacerTag = "#spacer";

struct Rgba {
    std::uint8_t r = 0;
    std::uint8_t g = 0;
    std::uint8_t b = 0;
    std::uint8_t a = 255;

    [[nodiscard]] bool opaque() const { return a == 255; }
    [[nodiscard]] bool transparent() const { return a == 0; }
    bool operator==(const Rgba& other) const {
        return r == other.r && g == other.g && b == other.b && a == other.a;
    }
};

struct Val {
    enum class Kind : std::uint8_t { None, Color, Px, Percent, Number, Keyword };

    Kind kind = Kind::None;
    Rgba color{};
    float number = 0.0f;
    std::string keyword;

    [[nodiscard]] bool is_color() const { return kind == Kind::Color; }
    [[nodiscard]] bool is_number() const { return kind == Kind::Number; }
    [[nodiscard]] bool is_length() const { return kind == Kind::Px || kind == Kind::Percent; }
    [[nodiscard]] bool is_keyword(std::string_view word) const {
        return kind == Kind::Keyword && keyword == word;
    }
};

struct IRNode {
    enum class Kind : std::uint8_t { Container, Text, Component };

    Kind kind = Kind::Container;
    std::string tag;  // source HTML tag, for comments in the generated code
    std::string text;
    std::string component;     // native component id when kind == Component
    std::string content_prop;  // manifest prop that receives the text
    std::string content;
    // Inline SVG markup for an <svg> node; the emitter forwards it verbatim.
    std::string svg_markup;
    std::vector<std::pair<std::string, std::string>> attrs;

    std::map<std::string, Val, std::less<>> styles;
    std::map<std::string, Val, std::less<>> hover_styles;

    std::vector<IRNode> children;
    bool block = true;
    // Container whose children all come from inline-level HTML: it lays out as
    // a wrapping row, which is the closest thing to inline flow.
    bool inline_flow = false;
    // CSS float on this node: 1 = left, 2 = right, 0 = none. BamboUI has no
    // float, so the parent turns its float siblings into a row.
    int float_side = 0;
    // Container that holds floated children: laid out as a non-stretching row.
    bool float_layout = false;
    // The document root (html/body). It always owns the page scroll viewport.
    bool page_root = false;
};

} // namespace bamboo::port
