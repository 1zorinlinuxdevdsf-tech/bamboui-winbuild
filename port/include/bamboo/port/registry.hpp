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
// The equivalence registry: the dictionary that makes the port a translation
// instead of a guess.
//
// Every CSS property owns a stable numeric ID. Both sides of the port resolve
// through that ID, never against each other:
//
//   css "border-radius" --+
//                         +--> PropEntry #37 --> Style::radius --> .rounded()
//   Element::rounded() ---+
//
// The same table also describes HTML: one TagEntry per tag says what it is in
// the document (block, inline, void, raw text...), what it becomes in BamboUI
// (a native component or a plain Element), and how its content translates
// (markdown wrapper, attribute -> manifest prop). No C++ file names a tag.
//
// That is what lets the same table drive web -> native and native -> web, and
// what turns "add filter: drop-shadow" into one data row instead of a parser
// change.

#include <cstddef>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace bamboo::port {

struct PropEntry {
    int id = 0;
    std::string name;
    std::string type = "keyword";  // color | length | length_px | number | enum | keyword
    bool inherit = false;
    // Text paint: the property belongs on a text() node when an inline tag
    // collapses into one. Data, so the pipeline keeps no list of its own.
    bool text = false;

    std::string method;     // Element mutator, e.g. "pt"
    std::string arg;        // float_px | length | number | color | int
    std::string enum_name;  // "Justify", "Align", "FontWeight", "TextAlign"
    std::string special;    // display | position | border | border-radius | box-shadow | ...
    std::string element_gap;  // reason the property has no Element mapping

    std::string component_prop;  // manifest prop, e.g. "background"
    std::string component_gap;   // reason the property has no manifest mapping

    [[nodiscard]] bool has_element() const {
        return element_gap.empty() && (!method.empty() || !special.empty());
    }
    [[nodiscard]] bool has_component() const {
        return !component_prop.empty() && component_gap.empty();
    }
};

// One HTML tag, as the registry describes it. `roles` are the buckets the
// pipeline asks about; the rest says what the tag becomes.
struct TagEntry {
    std::string tag;
    // block · text_block · inline · skip · void · raw_text · form_control ·
    // image · page_box · page_root · line_break
    std::vector<std::string> roles;

    // Native component this tag translates to, and the manifest prop that
    // receives its text. Empty for a plain element.
    std::string component;
    std::string content_prop;
    std::vector<std::pair<std::string, std::string>> attrs;  // html attr -> prop

    // <input type="submit"> is a button, not a field. Per-type override of the
    // component, the prop that receives the label and where that label lives.
    struct TypeOverride {
        std::string component;
        std::string content_prop;
        std::string content_attr;  // html attribute carrying the label
        std::string fallback;      // label when that attribute is empty
    };
    std::map<std::string, TypeOverride, std::less<>> type_overrides;

    // Reported when the tag ends with no children and no content: the web
    // platform draws something BamboUI has no node for yet.
    std::string empty_gap;

    // Minimum width for a short uppercase label (a currency code in a select).
    // Data, so the pipeline carries no page-specific constant.
    float short_label_min_width = 0.0f;

    [[nodiscard]] bool has_role(std::string_view role) const {
        for (const std::string& value : roles) {
            if (value == role) return true;
        }
        return false;
    }
};

// Inline markdown wrapper for one tag: <strong> -> "**". A link reads its href
// from `href_attr`, so [label](destination) keeps the destination.
struct MarkdownTag {
    std::string open;
    std::string close;
    std::string href_attr;
};

class Registry {
public:
    static std::optional<Registry> load(const std::string& dir, std::string* error);

    [[nodiscard]] const PropEntry* prop(std::string_view name) const;
    [[nodiscard]] bool inheritable(std::string_view name) const;

    // ── HTML equivalence ─────────────────────────────────────────────────
    [[nodiscard]] const TagEntry* tag(std::string_view name) const;
    [[nodiscard]] bool is_block(std::string_view tag) const;
    // Block tag whose content is inline text (p, h1..h6, li, ...). Only these
    // may collapse into a single text() node; a div keeps its box.
    [[nodiscard]] bool is_text_block(std::string_view tag) const;
    [[nodiscard]] bool is_inline(std::string_view tag) const;
    [[nodiscard]] bool is_skipped(std::string_view tag) const;
    [[nodiscard]] bool is_void(std::string_view tag) const;
    [[nodiscard]] bool is_raw_text(std::string_view tag) const;
    [[nodiscard]] bool is_form_control(std::string_view tag) const;
    [[nodiscard]] bool is_image(std::string_view tag) const;
    [[nodiscard]] bool is_svg(std::string_view tag) const;
    [[nodiscard]] bool is_page_box(std::string_view tag) const;
    [[nodiscard]] bool is_page_root(std::string_view tag) const;
    [[nodiscard]] bool is_line_break(std::string_view tag) const;
    [[nodiscard]] const TagEntry* component_for(std::string_view tag) const;
    // Name of the tag that owns the page root (from its role), so the
    // pipeline can synthesize it without naming <body>.
    [[nodiscard]] std::string page_root_tag() const;

    [[nodiscard]] const MarkdownTag* markdown_for(std::string_view tag) const;

    // Named HTML entity ("amp" -> "&"), empty when unknown.
    [[nodiscard]] std::string_view entity(std::string_view name) const;

    // Marker for one list row. The registry may template the index ("{n}. ").
    [[nodiscard]] std::string list_marker(std::string_view parent_tag, int index) const;

    // CSS keyword -> BamboUI enum member (element) or manifest string
    // (component). Empty when the registry has no equivalent.
    [[nodiscard]] std::string map_value(std::string_view prop, std::string_view css_value,
                                        bool component) const;

    [[nodiscard]] std::size_t property_count() const { return m_properties.size(); }
    [[nodiscard]] std::size_t tag_count() const { return m_tags.size(); }

private:
    std::map<std::string, PropEntry, std::less<>> m_properties;
    std::map<std::string, std::map<std::string, std::string, std::less<>>, std::less<>>
        m_values_element;
    std::map<std::string, std::map<std::string, std::string, std::less<>>, std::less<>>
        m_values_component;
    std::map<std::string, TagEntry, std::less<>> m_tags;
    std::map<std::string, MarkdownTag, std::less<>> m_markdown;
    std::map<std::string, std::string, std::less<>> m_list_markers;
    std::map<std::string, std::string, std::less<>> m_entities;
};

} // namespace bamboo::port
