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

#include <bamboo/port/pipeline.hpp>

#include <bamboo/port/css.hpp>
#include <bamboo/port/html.hpp>
#include <bamboo/port/values.hpp>

#include "cascade.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <iterator>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace bamboo::port {
namespace {

// ── inline text ────────────────────────────────────────────────────────────

// Inline pieces must read as one sentence: put a space at word boundaries
// but never before punctuation ("Architecture , however" is wrong).
void append_piece(std::string& out, const std::string& piece) {
    if (piece.empty()) return;
    if (!out.empty()) {
        const char prev = out.back();
        const char next = piece.front();
        const bool before_punctuation =
            std::string(".,;:!?)]}%").find(next) != std::string::npos;
        const bool after_open = std::string("([{/$").find(prev) != std::string::npos;
        if (!before_punctuation && !after_open && !is_space(prev) && !is_space(next)) {
            out += ' ';
        }
    }
    out += piece;
}

// Same as collapse_whitespace, but a newline is content (a <br> or a hard
// break), not collapsible whitespace.
std::string collapse_inline(std::string_view text) {
    std::string out;
    out.reserve(text.size());
    bool pending_space = false;
    for (char c : text) {
        if (c == '\n') {
            while (!out.empty() && out.back() == ' ') out.pop_back();
            out += '\n';
            pending_space = false;
            continue;
        }
        if (is_space(c)) {
            pending_space = !out.empty();
            continue;
        }
        if (pending_space) {
            out += ' ';
            pending_space = false;
        }
        out += c;
    }
    return out;
}

// The markdown wrappers (strong -> **, a -> [label](href)) are registry data:
// this function only knows how pieces join.
std::string inline_markdown(const Node& node, const Registry& registry) {
    std::string out;
    for (const auto& child : node.children) {
        if (child->tag == kTextTag) {
            append_piece(out, collapse_whitespace(child->text));
            continue;
        }
        if (registry.is_line_break(child->tag)) {
            append_piece(out, "\n");
            continue;
        }
        const std::string inner = inline_markdown(*child, registry);
        const MarkdownTag* markdown = registry.markdown_for(child->tag);
        if (markdown == nullptr) {
            append_piece(out, inner);
            continue;
        }
        if (markdown->href_attr.empty()) {
            append_piece(out, markdown->open + inner + markdown->close);
            continue;
        }
        const std::string& href = child->attr(markdown->href_attr);
        append_piece(out, href.empty() ? inner
                                       : markdown->open + inner + markdown->close + "(" + href + ")");
    }
    return collapse_inline(out);
}

bool has_box_style(const StyleMap& styles) {
    static const char* kBoxProps[] = {
        "box-shadow",   "position",     "width",       "height",
        "min-width",    "min-height",   "max-width",    "max-height",  "padding-top",
        "padding-right", "padding-bottom", "padding-left", "overflow"};
    for (const char* prop : kBoxProps) {
        const auto it = styles.find(prop);
        if (it == styles.end()) continue;
        // Zero-valued resets (min-height:0, padding:0, ...) paint nothing:
        // a heading must still fold into a text run when that is all it has.
        if ((it->second.kind == Val::Kind::Px || it->second.kind == Val::Kind::Number) &&
            std::fabs(it->second.number) < 0.01f) {
            continue;
        }
        return true;
    }
    // A transparent background paints nothing, so it does not justify keeping
    // an inline link as its own box; a border color without width is the same.
    if (const auto bg = styles.find("background-color");
        bg != styles.end() && bg->second.is_color() && !bg->second.color.transparent()) {
        return true;
    }
    if (const auto width = styles.find("border-width");
        width != styles.end() && width->second.number > 0.0f) {
        return true;
    }
    return false;
}

StyleMap text_inherited(const StyleMap& styles, const Registry& registry) {
    StyleMap out;
    for (const auto& [prop, value] : styles) {
        const PropEntry* entry = registry.prop(prop);
        if (entry != nullptr && entry->text) out[prop] = value;
    }
    return out;
}

std::string list_marker(const Node& node, const StyleMap& styles,
                        const Registry& registry) {
    const TagEntry* entry = registry.tag(node.tag);
    if (entry == nullptr || !entry->has_role("list_item") || node.parent == nullptr) {
        return {};
    }
    const TagEntry* parent = registry.tag(node.parent->tag);
    if (parent == nullptr || !parent->has_role("list")) return {};

    if (const auto type = styles.find("list-style-type");
        type != styles.end() && type->second.kind == Val::Kind::Keyword) {
        // The embedded font carries the bullet but not the geometric shapes,
        // so square/circle/disc fall through to the parent's own marker
        // instead of painting a missing glyph. `none` removes it entirely.
        if (type->second.keyword == "none") return {};
    }
    // `list-style: none` is part of the design of most nav bars: honour it
    // before synthesizing the marker.
    if (const auto style = styles.find("list-style"); style != styles.end()) {
        if (style->second.kind == Val::Kind::Keyword &&
            style->second.keyword.find("none") != std::string::npos) {
            return {};
        }
    }

    int index = 0;
    for (const auto& sibling : node.parent->children) {
        if (sibling->tag == node.tag) ++index;
        if (sibling.get() == &node) break;
    }
    return registry.list_marker(node.parent->tag, index);
}

// ── IR ──────────────────────────────────────────────────────────────────────


// ── inline svg ─────────────────────────────────────────────────────────────
// SVG inside the page is markup, not HTML: it has to reach the renderer as a
// self-contained <svg> string. Serialize the parsed subtree back to XML so a
// logo or icon keeps its paths, and re-case the few attributes HTML parsing
// lowercases.
std::string svg_attr_name(std::string_view lower) {
    if (lower == "viewbox") return "viewBox";
    if (lower == "preserveaspectratio") return "preserveAspectRatio";
    if (lower == "gradientunits") return "gradientUnits";
    if (lower == "gradienttransform") return "gradientTransform";
    if (lower == "patternunits") return "patternUnits";
    if (lower == "patterncontentunits") return "patternContentUnits";
    if (lower == "clippathunits") return "clipPathUnits";
    if (lower == "maskunits") return "maskUnits";
    if (lower == "markerunits") return "markerUnits";
    if (lower == "textlength") return "textLength";
    if (lower == "lengthadjust") return "lengthAdjust";
    return std::string(lower);
}

std::string svg_escape(std::string_view text) {
    std::string out;
    out.reserve(text.size());
    for (char c : text) {
        switch (c) {
        case '&': out += "&amp;"; break;
        case '<': out += "&lt;"; break;
        case '>': out += "&gt;"; break;
        case '"': out += "&quot;"; break;
        default: out += c; break;
        }
    }
    return out;
}

std::string svg_tag_name(std::string_view lower) {
    if (lower == "lineargradient") return "linearGradient";
    if (lower == "radialgradient") return "radialGradient";
    if (lower == "clippath") return "clipPath";
    if (lower == "foreignobject") return "foreignObject";
    if (lower == "textpath") return "textPath";
    if (lower == "feblend") return "feBlend";
    if (lower == "fegaussianblur") return "feGaussianBlur";
    if (lower == "fecolormatrix") return "feColorMatrix";
    return std::string(lower);
}

std::string serialize_svg(const Node& node) {
    const std::string tag_name = svg_tag_name(node.tag);
    std::string out = "<" + tag_name;
    for (const auto& [key, value] : node.attrs) {
        out += " " + svg_attr_name(key) + "=\"" + svg_escape(value) + "\"";
    }
    if (node.children.empty() && node.text.empty()) {
        out += "/>";
        return out;
    }
    out += ">";
    if (!node.text.empty()) out += svg_escape(node.text);
    for (const auto& child : node.children) out += serialize_svg(*child);
    out += "</" + tag_name + ">";
    return out;
}

// Reads percentage padding from an inline style attribute. Percentage padding
// is the pre-aspect-ratio idiom; the cascade drops it from float Edges, so it
// is read here as data for the aspect conversion.
float inline_percent_padding(const Node& node, std::string_view property) {
    const std::string style = node.attr("style");
    if (style.empty()) return 0.0f;
    for (const std::string& chunk : split_top_level(style, ';')) {
        const std::size_t colon = chunk.find(':');
        if (colon == std::string::npos) continue;
        if (trim(std::string_view(chunk).substr(0, colon)) != property) continue;
        std::string value = trim(std::string_view(chunk).substr(colon + 1));
        if (value.empty() || value.back() != '%') return 0.0f;
        value.pop_back();
        try {
            return std::stof(value);
        } catch (...) {
            return 0.0f;
        }
    }
    return 0.0f;
}

// Computed display decides inline vs block. Inline-flex is the common case in
// design systems: an icon or a button that flows with the text.
bool inline_display_of(const IRNode& child) {
    const auto it = child.styles.find("display");
    if (it == child.styles.end() || it->second.kind != Val::Kind::Keyword) return false;
    const std::string& value = it->second.keyword;
    return value == "inline" || value == "inline-block" || value == "inline-flex" ||
           value == "inline-grid" || value == "inline-table";
}

bool block_display_of(const IRNode& child) {
    const auto it = child.styles.find("display");
    if (it == child.styles.end() || it->second.kind != Val::Kind::Keyword) return false;
    const std::string& value = it->second.keyword;
    return value == "block" || value == "flex" || value == "grid" || value == "table";
}

bool is_inline_ir(const IRNode& child, const Registry& registry) {
    if (child.kind == IRNode::Kind::Text) return !child.block;
    if (inline_display_of(child)) return true;
    if (block_display_of(child)) return false;
    return registry.is_inline(child.tag) || registry.is_image(child.tag);
}

// CSS white-space collapsing keeps one space between inline siblings, but
// drops it against a block edge. The HTML text nodes carry their leading and
// trailing space; this is where it becomes meaningful (or not).
bool is_flex_display(const StyleMap& styles) {
    const auto it = styles.find("display");
    if (it == styles.end() || it->second.kind != Val::Kind::Keyword) return false;
    const std::string& value = it->second.keyword;
    return value == "flex" || value == "inline-flex" || value == "grid" ||
           value == "inline-grid";
}

void trim_inline_whitespace(std::vector<IRNode>& children, const Registry& registry,
                            bool flex_parent) {
    const auto not_space = [](char c) {
        return c != ' ' && c != '\t' && c != '\n' && c != '\r' && c != '\f' && c != '\v';
    };
    for (std::size_t i = 0; i < children.size(); ++i) {
        IRNode& child = children[i];
        if (child.kind != IRNode::Kind::Text || child.block) continue;
        const bool prev_inline = i > 0 && is_inline_ir(children[i - 1], registry);
        const bool next_inline =
            i + 1 < children.size() && is_inline_ir(children[i + 1], registry);
        std::string& text = child.text;
        if (!prev_inline) {
            std::size_t start = 0;
            while (start < text.size() && !not_space(text[start])) ++start;
            text.erase(0, start);
        }
        if (!next_inline) {
            std::size_t end = text.size();
            while (end > 0 && !not_space(text[end - 1])) --end;
            text.erase(end);
        }
    }
    std::vector<IRNode> cleaned;
    cleaned.reserve(children.size());
    for (IRNode& child : children) {
        if (child.kind == IRNode::Kind::Text && !child.block) {
            // A flex container ignores anonymous items that hold only white
            // space; keeping one would add an extra gap and shift the layout.
            if (flex_parent &&
                child.text.find_first_not_of(" \t\n\r\f\v") == std::string::npos) {
                continue;
            }
            if (child.text.empty()) continue;
        }
        cleaned.push_back(std::move(child));
    }
    children = std::move(cleaned);
}

std::optional<IRNode> build_ir(const Node& node, const StyleMap& parent_styles,
                               const std::vector<Rule>& rules, const Registry& registry,
                               Report& report);

std::vector<IRNode> group_inline_runs(std::vector<IRNode> nodes);

IRNode flush_run(std::vector<IRNode> run) {
    if (run.size() == 1) {
        run.front().block = true;
        return std::move(run.front());
    }
    IRNode row;
    row.kind = IRNode::Kind::Container;
    row.tag = kInlineRunTag;
    row.block = true;
    row.children = std::move(run);
    return row;
}

std::vector<IRNode> group_inline_runs(std::vector<IRNode> nodes) {
    std::vector<IRNode> out;
    std::vector<IRNode> run;
    for (auto& node : nodes) {
        if (node.kind == IRNode::Kind::Text && !node.block) {
            run.push_back(std::move(node));
            continue;
        }
        if (!run.empty()) {
            out.push_back(flush_run(std::move(run)));
            run.clear();
        }
        out.push_back(std::move(node));
    }
    if (!run.empty()) out.push_back(flush_run(std::move(run)));
    return out;
}

// ── grid ───────────────────────────────────────────────────────────────────
// BamboUI is flexbox-only, so a grid becomes a wrapping row whose items are
// sized from the declared tracks. One column definition drives both the
// container (row + wrap) and every child (its width), which is what keeps the
// approximation local and predictable.

struct GridSpec {
    int columns = 0;
    // Fraction of the row each column owns. Already normalized to sum 1.
    std::vector<float> fractions;
    float gap = 0.0f;
};

float parse_leading_float(std::string_view text, float fallback) {
    std::string value(text);
    try {
        return std::stof(value, nullptr);
    } catch (...) {
        return fallback;
    }
}

// "1fr" -> 1, "minmax(0, 2fr)" -> 2, "auto" -> 1.
float track_fraction(std::string_view token) {
    const std::size_t fr = token.find("fr");
    if (fr != std::string_view::npos) {
        std::size_t start = fr;
        while (start > 0 && (std::isdigit(static_cast<unsigned char>(token[start - 1])) ||
                            token[start - 1] == '.')) {
            --start;
        }
        if (start < fr) {
            return std::max(0.01f, parse_leading_float(token.substr(start, fr - start), 1.0f));
        }
    }
    return 1.0f;
}

// Smallest px a repeat(auto-fill, ...) track can take, or 0 when unknown.
float auto_repeat_min(std::string_view tracks) {
    const std::size_t minmax = tracks.find("minmax(");
    if (minmax == std::string_view::npos) return 0.0f;
    const std::size_t open = tracks.find('(', minmax);
    const std::size_t comma = tracks.find(',', open);
    if (open == std::string_view::npos || comma == std::string_view::npos) return 0.0f;
    const std::string first = trim(tracks.substr(open + 1, comma - open - 1));
    const auto length = parse_length(first);
    if (length && (length->unit == "px" || length->unit == "num")) return length->value;
    return 0.0f;
}

GridSpec grid_spec(const StyleMap& styles, float available_width) {
    GridSpec spec;
    const auto display = styles.find("display");
    if (display == styles.end() || display->second.kind != Val::Kind::Keyword ||
        (display->second.keyword != "grid" && display->second.keyword != "inline-grid")) {
        return spec;
    }
    if (const auto gap = styles.find("gap");
        gap != styles.end() && gap->second.kind == Val::Kind::Px) {
        spec.gap = gap->second.number;
    }

    std::vector<float> tracks;
    const auto tpl = styles.find("grid-template-columns");
    if (tpl == styles.end() || tpl->second.kind != Val::Kind::Keyword ||
        tpl->second.keyword == "none") {
        tracks.push_back(1.0f);
    } else {
        for (const std::string& part : split_top_level(tpl->second.keyword, ' ')) {
            const std::string token = trim(part);
            if (token.empty()) continue;
            if (token.rfind("repeat(", 0) == 0) {
                const std::size_t open = token.find('(');
                const std::size_t close = token.rfind(')');
                if (open == std::string::npos || close <= open) continue;
                const std::string inner = token.substr(open + 1, close - open - 1);
                std::vector<std::string> pieces = split_top_level(inner, ',');
                if (pieces.size() < 2) continue;
                const std::string count = trim(pieces[0]);
                std::string rest;
                for (std::size_t i = 1; i < pieces.size(); ++i) {
                    if (!rest.empty()) rest += ' ';
                    rest += trim(pieces[i]);
                }
                int times = 0;
                if (count == "auto-fill" || count == "auto-fit") {
                    const float minimum = auto_repeat_min(rest);
                    const float width = available_width > 0.0f ? available_width : 1280.0f;
                    times = minimum > 0.0f ? std::max(1, int(width / minimum)) : 1;
                } else {
                    times = std::max(1, std::atoi(count.c_str()));
                }
                times = std::min(times, 24);
                for (int i = 0; i < times; ++i) {
                    for (const std::string& track : split_top_level(rest, ' ')) {
                        const std::string item = trim(track);
                        if (!item.empty()) tracks.push_back(track_fraction(item));
                    }
                }
                continue;
            }
            tracks.push_back(track_fraction(token));
        }
        if (tracks.empty()) tracks.push_back(1.0f);
    }

    float total = 0.0f;
    for (const float value : tracks) total += value;
    spec.columns = int(tracks.size());
    spec.fractions.reserve(tracks.size());
    for (const float value : tracks) spec.fractions.push_back(total > 0.0f ? value / total : 0.0f);
    return spec;
}

int parse_int(std::string_view text, int fallback) {
    try {
        return std::stoi(std::string(text));
    } catch (...) {
        return fallback;
    }
}

// How many columns a grid item covers: "span 2", "1 / 3", "2 / -1".
int grid_span(std::string_view raw, int columns) {
    const std::string text = trim(raw);
    if (text.empty()) return 1;
    if (text.rfind("span", 0) == 0) {
        return std::clamp(parse_int(text.substr(4), 1), 1, columns);
    }
    const std::size_t slash = text.find('/');
    if (slash == std::string::npos) return 1;
    const std::string left = trim(text.substr(0, slash));
    const std::string right = trim(text.substr(slash + 1));
    const int start = std::max(1, parse_int(left, 1));
    if (right.rfind("span", 0) == 0) {
        return std::clamp(parse_int(right.substr(4), 1), 1, columns);
    }
    if (right == "-1") return std::max(1, columns - start + 1);
    const int end = parse_int(right, start + 1);
    return std::clamp(end - start, 1, columns);
}

// Fraction of the row covered by `span` columns starting at `cell`.
float span_fraction(const GridSpec& grid, int cell, int span) {
    float sum = 0.0f;
    for (int i = 0; i < span; ++i) {
        sum += grid.fractions[std::size_t((cell + i) % grid.columns)];
    }
    return sum;
}

std::vector<IRNode> build_children(const Node& node, const StyleMap& styles,
                                   const std::vector<Rule>& rules, const Registry& registry,
                                   Report& report) {
    // A grid parent sizes its items, so it has to know its own tracks before
    // the children are built.
    float content_width = 0.0f;
    if (const auto width = styles.find("width");
        width != styles.end() && width->second.kind == Val::Kind::Px) {
        float padding = 0.0f;
        if (const auto p = styles.find("padding-top"); p != styles.end()) {
            padding = p->second.number;
        }
        content_width = std::max(0.0f, width->second.number - padding * 2.0f);
    }
    const GridSpec grid = grid_spec(styles, content_width);
    int cell = 0;
    bool grid_overflow = false;

    std::vector<IRNode> children;
    for (const auto& child : node.children) {
        if (child->tag == kTextTag) {
            const std::string text = collapse_whitespace(child->text);
            if (text.empty()) continue;
            IRNode text_node;
            text_node.kind = IRNode::Kind::Text;
            text_node.tag = kTextTag;
            text_node.text = text;
            text_node.styles = text_inherited(styles, registry);
            text_node.block = false;
            if (grid.columns > 0) {
                const float fraction = span_fraction(grid, cell, 1);
                text_node.styles["width"] = Val{Val::Kind::Percent, {}, fraction * 100.0f, {}};
                ++cell;
            }
            children.push_back(std::move(text_node));
            continue;
        }
        if (auto built = build_ir(*child, styles, rules, registry, report)) {
            const auto position = built->styles.find("position");
            const bool absolute = position != built->styles.end() &&
                                  position->second.kind == Val::Kind::Keyword &&
                                  (position->second.keyword == "absolute" ||
                                   position->second.keyword == "fixed");
            if (grid.columns > 0 && !absolute) {
                int span = 1;
                if (const auto column = built->styles.find("grid-column");
                    column != built->styles.end() && column->second.kind == Val::Kind::Keyword) {
                    span = grid_span(column->second.keyword, grid.columns);
                }
                if (cell % grid.columns + span > grid.columns) cell += grid.columns - cell % grid.columns;
                const float fraction = span_fraction(grid, cell, span);
                float scale = 1.0f;
                if (const auto width = built->styles.find("width");
                    width != built->styles.end() && width->second.kind == Val::Kind::Percent) {
                    scale = width->second.number / 100.0f;
                }
                if (content_width > 0.0f) {
                    float px_width = (content_width - grid.gap * float(grid.columns - 1)) * fraction;
                    px_width += grid.gap * float(span - 1);
                    built->styles["width"] =
                        Val{Val::Kind::Px, {}, std::max(0.0f, px_width * scale), {}};
                } else {
                    built->styles["width"] =
                        Val{Val::Kind::Percent, {}, fraction * 100.0f * scale, {}};
                }
                cell += span;
            }
            grid_overflow = grid_overflow || cell > grid.columns * 64;
            children.push_back(std::move(*built));
        }
    }
    (void)grid_overflow;

    // A percentage margin on a flex-row child is a grid offset (Bootstrap offset
    // columns). BamboUI margins are pixel edges, so the offset becomes a spacer
    // of that percentage before the child.
    {
        bool row_layout = false;
        if (const auto display = styles.find("display");
            display != styles.end() && display->second.kind == Val::Kind::Keyword &&
            (display->second.keyword == "flex" || display->second.keyword == "inline-flex")) {
            row_layout = true;
            if (const auto direction = styles.find("flex-direction");
                direction != styles.end() && direction->second.kind == Val::Kind::Keyword &&
                (direction->second.keyword == "column" ||
                 direction->second.keyword == "column-reverse")) {
                row_layout = false;
            }
        }
        if (row_layout) {
            std::vector<IRNode> spaced;
            spaced.reserve(children.size() + 2);
            for (IRNode& child : children) {
                const auto margin = child.styles.find("margin-left");
                const bool percent_margin =
                    margin != child.styles.end() &&
                    (margin->second.kind == Val::Kind::Percent ||
                     (margin->second.kind == Val::Kind::Keyword &&
                      margin->second.is_keyword("percent")));
                if (percent_margin && margin->second.number > 0.0f) {
                    IRNode spacer;
                    spacer.kind = IRNode::Kind::Container;
                    spacer.tag = kSpacerTag;
                    spacer.block = true;
                    spacer.styles["width"] =
                        Val{Val::Kind::Percent, {}, margin->second.number, {}};
                    spaced.push_back(std::move(spacer));
                    child.styles.erase(margin);
                }
                spaced.push_back(std::move(child));
            }
            children.swap(spaced);
        }
    }

    // CSS flex items shrink by default, so `width:100%` on a row child does not
    // overflow: the items share the row. BamboUI only gives space back to
    // items that grow, so a literal 100% width is emitted as an equal share of
    // the row. This is what keeps nav lists and tab bars inside the page.
    bool is_flex = false;
    bool is_column = false;
    if (const auto display = styles.find("display");
        display != styles.end() && display->second.kind == Val::Kind::Keyword &&
        (display->second.keyword == "flex" || display->second.keyword == "inline-flex")) {
        is_flex = true;
        if (const auto direction = styles.find("flex-direction");
            direction != styles.end() && direction->second.kind == Val::Kind::Keyword &&
            (direction->second.keyword == "column" ||
             direction->second.keyword == "column-reverse")) {
            is_column = true;
        }
    }
    bool is_wrap = false;
    if (const auto wrap = styles.find("flex-wrap");
        wrap != styles.end() && wrap->second.kind == Val::Kind::Keyword &&
        (wrap->second.keyword == "wrap" || wrap->second.keyword == "wrap-reverse")) {
        is_wrap = true;
    }
    const bool flex_row = is_flex && !is_column;
    if (flex_row && !is_wrap) {
        int in_flow = 0;
        for (const IRNode& child : children) {
            const auto position = child.styles.find("position");
            const bool absolute = position != child.styles.end() &&
                                  position->second.kind == Val::Kind::Keyword &&
                                  (position->second.keyword == "absolute" ||
                                   position->second.keyword == "fixed");
            if (!absolute) ++in_flow;
        }
        if (in_flow > 1) {
            // Only a row with a known width can share space by percentage.
            // An auto-width row shrink-wraps, so `width:100%` items must keep
            // their content size instead of collapsing to equal slivers.
            bool parent_definite = false;
            for (const char* key : {"width", "max-width", "min-width"}) {
                const auto own = styles.find(key);
                if (own != styles.end() && own->second.kind != Val::Kind::None &&
                    !own->second.is_keyword("auto")) {
                    parent_definite = true;
                    break;
                }
            }
            for (IRNode& child : children) {
                const auto position = child.styles.find("position");
                const bool absolute = position != child.styles.end() &&
                                      position->second.kind == Val::Kind::Keyword &&
                                      (position->second.keyword == "absolute" ||
                                       position->second.keyword == "fixed");
                if (absolute) continue;
                if (child.styles.find("flex-grow") != child.styles.end() ||
                    child.styles.find("flex-basis") != child.styles.end()) {
                    continue;
                }
                const auto width = child.styles.find("width");
                if (width == child.styles.end() ||
                    width->second.kind != Val::Kind::Percent ||
                    width->second.number < 99.5f) {
                    continue;
                }
                child.styles.erase("width");
                if (parent_definite) {
                    child.styles["flex-grow"] = Val{Val::Kind::Number, {}, 1.0f, {}};
                    child.styles["flex-basis"] = Val{Val::Kind::Px, {}, 0.0f, {}};
                }
            }
        }
    }

    // Bootstrap-style grids wrap a floated column in a bare inline <a>/<span>:
    // the column's percentage width belongs to the grid row, not to the inline
    // wrapper. Promote the width to the wrapper so the columns stay columns
    // instead of collapsing to their text's character width.
    const bool inline_row =
        children.size() > 1 &&
        std::all_of(children.begin(), children.end(), [&registry](const IRNode& child) {
            if (child.kind == IRNode::Kind::Text) return !child.block;
            return registry.is_inline(child.tag) || registry.is_image(child.tag);
        });
    if ((flex_row && is_wrap) || inline_row) {
        for (IRNode& child : children) {
            if (child.styles.find("width") != child.styles.end()) continue;
            if (child.children.size() != 1) continue;
            IRNode& only = child.children.front();
            const auto width = only.styles.find("width");
            if (width == only.styles.end() || width->second.kind != Val::Kind::Percent) {
                continue;
            }
            if (width->second.number < 1.0f || width->second.number > 99.0f) continue;
            child.styles["width"] = width->second;
            only.styles.erase("width");
        }
    }

    const bool has_float = std::any_of(children.begin(), children.end(),
                                       [](const IRNode& c) { return c.float_side != 0; });
    if (!has_float) return children;

    // Floats have no flex equivalent, so the closest faithful layout is a row:
    // a left float and the flow next to it become siblings, and a right float
    // is pushed to the far edge by a growing spacer.
    // A right float among block siblings (a submit button at the end of a
    // form) only needs to move to the right edge of its own line, which is
    // align_self in a column. Turning the parent into a row would put the
    // label and the fields side by side, which CSS does not do.
    const bool has_float_left = std::any_of(
        children.begin(), children.end(), [](const IRNode& c) { return c.float_side == 1; });
    const bool inline_context = std::all_of(children.begin(), children.end(), [&](const IRNode& c) {
        if (c.float_side != 0) return true;
        if (c.kind == IRNode::Kind::Text) return !c.block;
        return registry.is_inline(c.tag) || registry.is_image(c.tag);
    });
    if (!has_float_left && !inline_context) {
        for (auto& child : children) {
            if (child.float_side != 2) continue;
            Val align;
            align.kind = Val::Kind::Keyword;
            align.keyword = "flex-end";
            child.styles["align-self"] = align;
            child.float_side = 0;
        }
        return children;
    }

    std::vector<IRNode> out;
    float left_width = 0.0f;
    for (auto& child : children) {
        if (child.float_side == 2) {
            IRNode push;
            push.kind = IRNode::Kind::Container;
            push.tag = kSpacerTag;
            push.block = true;
            out.push_back(std::move(push));
        }
        if (child.float_side == 1) {
            const auto width = child.styles.find("width");
            if (width != child.styles.end() && width->second.kind == Val::Kind::Px) {
                left_width += width->second.number;
            }
        } else if (left_width > 0.0f) {
            // The next block often repeats the float width as a clearing
            // margin. The row already reserves that space, so keeping the
            // margin would push the content twice as far.
            const auto margin = child.styles.find("margin-left");
            if (margin != child.styles.end() && margin->second.kind == Val::Kind::Px &&
                std::fabs(margin->second.number - left_width) < 0.5f) {
                child.styles.erase(margin);
                report.note("float column: dropped margin-left matching the floated width");
            }
        }
        out.push_back(std::move(child));
    }
    return out;
}

std::optional<IRNode> build_ir(const Node& node, const StyleMap& parent_styles,
                               const std::vector<Rule>& rules, const Registry& registry,
                               Report& report) {
    const std::string& tag = node.tag;
    if (registry.is_skipped(tag)) return std::nullopt;

    StyleMap hover;
    StyleMap styles = resolve_styles(node, parent_styles, rules, registry, report, &hover);
    int float_side = 0;
    if (const auto it = styles.find("float"); it != styles.end()) {
        if (it->second.is_keyword("left")) float_side = 1;
        else if (it->second.is_keyword("right")) float_side = 2;
        styles.erase(it);
    }
    // Floats do not apply to flex items: Bootstrap's
    // `.input-group .form-control { float: left }` must not turn a flex
    // fieldset into a wrapped float row.
    if (const auto parent_display = parent_styles.find("display");
        parent_display != parent_styles.end() &&
        parent_display->second.kind == Val::Kind::Keyword) {
        const std::string& pv = parent_display->second.keyword;
        if (pv == "flex" || pv == "inline-flex" || pv == "grid" || pv == "inline-grid" ||
            pv == "table" || pv == "inline-table") {
            float_side = 0;
        }
    }
    styles.erase("clear");
    // visibility:hidden keeps the box but paints no content. BamboUI has no
    // visibility flag, so a hidden node is dropped: the design-system pattern
    // it comes from is a measuring/indicator span whose text must not show.
    if (const auto visibility = styles.find("visibility");
        visibility != styles.end() && visibility->second.kind == Val::Kind::Keyword &&
        (visibility->second.keyword == "hidden" ||
         visibility->second.keyword == "collapse")) {
        report.drop("<" + tag + "> visibility:" + visibility->second.keyword);
        return std::nullopt;
    }
    bool display_block = false;
    if (const auto display = styles.find("display"); display != styles.end()) {
        const std::string& value = display->second.keyword;
        if (value == "none") {
            report.drop("<" + tag + "> display:none");
            return std::nullopt;
        }
        // `display:block` on an inline tag (a <small class="db">) makes it a
        // block of its own: it must not be folded into the parent text run.
        display_block = value == "block";
        if (value == "grid" || value == "inline-grid") {
            // A grid with no track list (or one track) is a column: using the
            // real flex column keeps its height exact. Multi-track grids keep
            // the wrapping-row approximation below.
            const auto tpl = styles.find("grid-template-columns");
            const bool single_column =
                tpl == styles.end() || tpl->second.is_keyword("none") ||
                (tpl->second.keyword.find(' ') == std::string::npos &&
                 tpl->second.keyword.find("repeat(") == std::string::npos);
            if (single_column) {
                styles["display"] = Val{Val::Kind::Keyword, {}, 0.0f, "flex"};
                styles["flex-direction"] = Val{Val::Kind::Keyword, {}, 0.0f, "column"};
                styles["flex-wrap"] = Val{Val::Kind::Keyword, {}, 0.0f, "nowrap"};
            } else {
                report.gap("display", value + " approximated as a wrapping flex row");
            }
        } else if (value == "table" || value == "inline-table") {
            report.gap("display", value + " has no BamboUI layout: approximated as flex column");
        }
    }
    if (const auto position = styles.find("position"); position != styles.end()) {
        const std::string& value = position->second.keyword;
        if (value != "static" && value != "relative" && value != "absolute") {
            report.gap("position", value + " approximated as absolute");
        }
    }

    // The classic CSS aspect box: position:relative; width:100%;
    // padding-bottom:133.333%. Translate it to a real aspect ratio so layout
    // can give the wrapper a height instead of collapsing to 0.
    {
        const auto position = styles.find("position");
        const bool anchored =
            position != styles.end() && position->second.kind == Val::Kind::Keyword &&
            (position->second.keyword == "relative" ||
             position->second.keyword == "absolute" ||
             position->second.keyword == "fixed");
        const auto height = styles.find("height");
        const bool auto_height =
            height == styles.end() || height->second.is_keyword("auto") ||
            height->second.kind == Val::Kind::None;
        if (anchored && auto_height) {
            float percent = 0.0f;
            for (const char* key : {"padding-bottom", "padding-top"}) {
                if (const auto pad = styles.find(key);
                    pad != styles.end() && pad->second.kind == Val::Kind::Percent) {
                    percent = pad->second.number;
                    styles.erase(key);
                    break;
                }
                if (percent <= 0.0f) percent = inline_percent_padding(node, key);
            }
            if (percent >= 5.0f) {
                styles["aspect-ratio"] =
                    Val{Val::Kind::Number, {}, 100.0f / percent, {}};
                report.note("percentage padding converted to aspect-ratio");
            }
        }
    }

    // <img width height> are used as a size hint when CSS does not set one;
    // replaced elements need a box to paint into.
    if (registry.is_image(tag)) {
        const auto set_attr_size = [&](const char* attr, const char* prop) {
            if (styles.find(prop) != styles.end()) return;
            const std::string value = node.attr(attr);
            if (value.empty()) return;
            const auto length = parse_length(value);
            if (!length) return;
            if (length->unit == "px" || length->unit == "num") {
                styles[prop] = Val{Val::Kind::Px, {}, length->value, {}};
            } else if (length->unit == "%") {
                styles[prop] = Val{Val::Kind::Percent, {}, length->value, {}};
            }
        };
        set_attr_size("width", "width");
        set_attr_size("height", "height");
    }

    // Inline SVG becomes an icon node carrying its own markup.
    if (registry.is_svg(tag)) {
        IRNode out;
        out.kind = IRNode::Kind::Container;
        out.tag = tag;
        out.styles = styles;
        out.hover_styles = hover;
        out.svg_markup = serialize_svg(node);
        const auto set_size = [&](const char* attr, const char* prop) {
            if (out.styles.find(prop) != out.styles.end()) return;
            const std::string value = node.attr(attr);
            if (value.empty()) return;
            if (const auto length = parse_length(value); length) {
                if (length->unit == "px" || length->unit == "num") {
                    out.styles[prop] = Val{Val::Kind::Px, {}, length->value, {}};
                } else if (length->unit == "%") {
                    out.styles[prop] = Val{Val::Kind::Percent, {}, length->value, {}};
                }
            }
        };
        set_size("width", "width");
        set_size("height", "height");
        return out;
    }

    if (const TagEntry* component = registry.component_for(tag)) {
        if (component->has_role("image")) {
            const std::string& src = node.attr("src");
            if (src.rfind("http://", 0) == 0 || src.rfind("https://", 0) == 0 ||
                src.rfind("//", 0) == 0) {
                report.note("remote image is not downloaded: " + src);
            }
        }
        for (const auto& child : node.children) {
            if (child->tag != kTextTag && !registry.is_skipped(child->tag)) {
                report.gap("<" + tag + "> children",
                           "nested elements inside a native component flatten to text");
                break;
            }
        }

        // <input type=submit|button|reset> is a button, not a text field:
        // browsers paint it as the same pressable control as <button>. The
        // mapping is data (type_overrides), including the label it falls back to.
        std::string component_id = component->component;
        std::string content_prop = component->content_prop;
        std::string content = text_of(node);
        if (const auto override = component->type_overrides.find(lower_ascii(node.attr("type")));
            override != component->type_overrides.end()) {
            component_id = override->second.component;
            content_prop = override->second.content_prop;
            content = override->second.content_attr.empty()
                          ? std::string()
                          : node.attr(override->second.content_attr);
            if (content.empty()) content = override->second.fallback;
        }

        IRNode out;
        out.kind = IRNode::Kind::Component;
        out.tag = tag;
        out.styles = styles;
        out.hover_styles = hover;
        out.component = component_id;
        out.content_prop = content_prop;
        out.content = content;
        out.attrs = node.attrs;
        out.float_side = float_side;
        // A short all-caps label (a currency code) is a selector, not a word:
        // reserve the minimum the registry declares so it is not ellipsized.
        if (content.size() <= 4 && component->short_label_min_width > 0.0f &&
            std::all_of(content.begin(), content.end(), [](unsigned char c) {
                return c >= 'A' && c <= 'Z';
            })) {
            out.styles["min-width"] =
                Val{Val::Kind::Px, {}, component->short_label_min_width, {}};
        }
        return out;
    }

    const TagEntry* entry = registry.tag(tag);
    std::vector<IRNode> children = build_children(node, styles, rules, registry, report);

    if (children.empty()) {
        if (entry != nullptr && !entry->empty_gap.empty()) {
            report.gap("<" + tag + ">", entry->empty_gap);
        }
        // An empty box with paint (card, spacer, divider) is still a box.
        if (!styles.empty() && registry.is_block(tag)) {
            IRNode out;
            out.kind = IRNode::Kind::Container;
            out.tag = tag;
            out.attrs = node.attrs;
            out.styles = styles;
            out.hover_styles = hover;
            out.block = true;
            out.float_side = float_side;
            return out;
        }
        return std::nullopt;
    }

    const bool all_inline_text = std::all_of(children.begin(), children.end(), [](const IRNode& c) {
        return c.kind == IRNode::Kind::Text && !c.block;
    });

    if (all_inline_text) {
        const std::string content = inline_markdown(node, registry);
        // Only text-bearing blocks collapse into one text() run, and only when
        // they carry no box paint: a div/section keeps its box and styles.
        if (registry.is_text_block(tag) && !has_box_style(styles)) {
            if (!content.empty()) {
                IRNode out;
                out.kind = IRNode::Kind::Text;
                out.tag = tag;
                out.text = list_marker(node, styles, registry) + content;
                out.attrs = node.attrs;
                out.styles = styles;
                out.hover_styles = hover;
                out.block = true;
                out.float_side = float_side;
                return out;
            }
            return std::nullopt;
        }
        const bool known = registry.is_block(tag) || registry.is_inline(tag);
        // An inline tag that paints a box (badge, pill, chip) keeps its box;
        // collapsing it to text() would throw the background and padding away.
        if ((registry.is_inline(tag) && !has_box_style(styles)) ||
            (!known && !content.empty())) {
            IRNode out;
            out.kind = IRNode::Kind::Text;
            out.tag = tag;
            out.text = content;
            out.attrs = node.attrs;
            out.styles = text_inherited(styles, registry);
            out.hover_styles = hover;
            out.block = display_block;
            out.float_side = float_side;
            return out;
        }
    }

    trim_inline_whitespace(children, registry, is_flex_display(styles));
    const bool inline_flow = std::all_of(
        children.begin(), children.end(),
        [&registry](const IRNode& child) { return is_inline_ir(child, registry); });

    IRNode out;
    out.kind = IRNode::Kind::Container;
    out.tag = tag;
    out.attrs = node.attrs;
    out.styles = styles;
    out.hover_styles = hover;
    out.block = true;
    out.inline_flow = inline_flow;
    out.float_side = float_side;
    out.float_layout = std::any_of(children.begin(), children.end(),
                                   [](const IRNode& c) { return c.float_side != 0; });
    out.children = group_inline_runs(std::move(children));
    return out;
}

} // namespace

PortResult port_document(std::string_view html, const std::vector<std::string>& stylesheets,
                         const Registry& registry, const SheetLoader& loader) {
    PortResult result;

    HtmlDocument document = parse_html(html, registry);
    Node* root = document.root.get();

    std::vector<std::string> linked;
    for (const std::string& href : document.links) {
        if (loader) {
            if (auto content = loader(href)) {
                linked.push_back(std::move(*content));
                result.report.note("linked stylesheet bundled: " + href);
                continue;
            }
        }
        result.report.note("external stylesheet '" + href + "' not loaded: pass it with --css");
    }

    std::vector<Rule> rules;
    int order = 0;
    // Cascade order: --css extras, then linked sheets, then inline <style>
    // (which is the last thing the document declares, so it wins).
    std::vector<std::string> sheets = stylesheets;
    sheets.insert(sheets.end(), linked.begin(), linked.end());
    sheets.insert(sheets.end(), document.styles.begin(), document.styles.end());
    for (const std::string& sheet : sheets) {
        CssScan scan = parse_stylesheet(sheet, order);
        for (const std::string& note : scan.notes) result.report.note(note);
        if (!scan.rules.empty()) {
            order = scan.rules.back().order + 1;
        }
        rules.insert(rules.end(), std::make_move_iterator(scan.rules.begin()),
                     std::make_move_iterator(scan.rules.end()));
    }

    set_root_font_px(detect_root_font(rules));

    // Locate the page boxes. Browsers synthesize <body> when the markup omits
    // it, and html/body are where the page background, ink color and scroll
    // live, so those styles belong on the ported root, not on a lost wrapper.
    // Which tags those are is registry data, not a name in this function.
    Node* html_node = nullptr;
    Node* body_node = nullptr;
    for (const auto& child : root->children) {
        if (!registry.is_page_box(child->tag)) continue;
        if (registry.is_page_root(child->tag)) body_node = child.get();
        else html_node = child.get();
    }
    if (html_node != nullptr && body_node == nullptr) {
        for (const auto& child : html_node->children) {
            if (registry.is_page_root(child->tag)) {
                body_node = child.get();
                break;
            }
        }
    }

    const std::string page_root_tag = registry.page_root_tag();

    if (html_node != nullptr || body_node != nullptr) {
        StyleMap html_styles;
        if (html_node != nullptr) {
            html_styles =
                resolve_styles(*html_node, StyleMap{}, rules, registry, result.report, nullptr);
        }
        Node synthetic_body;
        synthetic_body.tag = page_root_tag;
        synthetic_body.parent = html_node;
        const Node& body = body_node != nullptr ? *body_node : synthetic_body;
        const StyleMap body_styles =
            resolve_styles(body, html_styles, rules, registry, result.report, nullptr);
        StyleMap merged = html_styles;
        for (const auto& [prop, value] : body_styles) merged[prop] = value;

        IRNode page;
        page.kind = IRNode::Kind::Container;
        page.tag = page_root_tag;
        page.block = true;
        page.page_root = true;
        page.styles = std::move(merged);
        const Node& content = body_node != nullptr ? *body_node : *html_node;
        std::vector<IRNode> page_children =
            build_children(content, page.styles, rules, registry, result.report);
        trim_inline_whitespace(page_children, registry, is_flex_display(page.styles));
        page.children = group_inline_runs(std::move(page_children));
        page.float_layout = std::any_of(page.children.begin(), page.children.end(),
                                        [](const IRNode& c) { return c.float_side != 0; });
        if (page.children.empty()) {
            result.report.gap("document", "nothing ported: no renderable content");
            return result;
        }
        result.root = std::move(page);
        return result;
    }

    std::vector<IRNode> top;
    for (const auto& child : root->children) {
        if (child->tag == kTextTag) continue;
        if (auto built = build_ir(*child, StyleMap{}, rules, registry, result.report)) {
            top.push_back(std::move(*built));
        }
    }

    trim_inline_whitespace(top, registry, false);
    top = group_inline_runs(std::move(top));
    if (top.empty()) {
        result.report.gap("document", "nothing ported: no renderable content");
        return result;
    }
    if (top.size() == 1) {
        result.root = std::move(top.front());
    } else {
        IRNode document_node;
        document_node.kind = IRNode::Kind::Container;
        document_node.tag = kDocumentTag;
        document_node.children = std::move(top);
        result.root = std::move(document_node);
    }
    return result;
}

// ── remote assets ──────────────────────────────────────────────────────────

namespace {

// A URL is mapped to a local file by its file name: the fetch script saves
// every asset under that name, so no URL bookkeeping is needed on disk.
std::string local_asset_for(const std::string& url, const std::string& directory) {
    if (directory.empty()) return {};
    std::string clean = url;
    if (const std::size_t cut = clean.find_first_of("?#"); cut != std::string::npos) {
        clean.resize(cut);
    }
    if (clean.rfind("data:", 0) == 0) return {};
    // Remote, protocol-relative, root-relative and page-relative URLs all
    // resolve by file name: the fetch script saves every asset under it.
    const std::size_t slash = clean.find_last_of('/');
    std::string name = slash == std::string::npos ? clean : clean.substr(slash + 1);
    if (name.empty() || name.find('.') == std::string::npos) return {};

    std::error_code error;
    const std::filesystem::path candidate = std::filesystem::path(directory) / name;
    if (!std::filesystem::is_regular_file(candidate, error)) return {};
    return candidate.string();
}

std::string url_inside(const std::string& raw) {
    const std::size_t open = raw.find("url(");
    if (open == std::string::npos) return {};
    const std::size_t close = raw.find(')', open);
    if (close == std::string::npos) return {};
    std::string url = trim(raw.substr(open + 4, close - open - 4));
    if (url.size() >= 2 && (url.front() == '"' || url.front() == '\'') &&
        url.back() == url.front()) {
        url = url.substr(1, url.size() - 2);
    }
    return url;
}

void rewrite_assets(IRNode& node, const std::string& directory, int& mapped) {
    for (auto& [key, value] : node.attrs) {
        if (key != "src" && key != "href" && key != "poster") continue;
        const std::string local = local_asset_for(value, directory);
        if (local.empty()) continue;
        value = local;
        ++mapped;
    }
    if (const auto background = node.styles.find("background-image");
        background != node.styles.end() && background->second.kind == Val::Kind::Keyword) {
        const std::string url = url_inside(background->second.keyword);
        const std::string local = local_asset_for(url, directory);
        if (!local.empty()) {
            background->second.keyword = "url(" + local + ")";
            ++mapped;
        }
    }
    for (IRNode& child : node.children) rewrite_assets(child, directory, mapped);
}

} // namespace

int map_remote_assets(IRNode& root, const std::string& assets_dir) {
    int mapped = 0;
    rewrite_assets(root, assets_dir, mapped);
    return mapped;
}

// ── intrinsic image sizes ──────────────────────────────────────────────────

namespace {

struct ImageSize {
    float w = 0.0f;
    float h = 0.0f;
    bool ok() const { return w > 0.0f && h > 0.0f; }
};

float svg_length(std::string_view raw) {
    std::size_t end = 0;
    while (end < raw.size() &&
           (std::isdigit(static_cast<unsigned char>(raw[end])) || raw[end] == '.' ||
            raw[end] == '-')) {
        ++end;
    }
    try {
        return std::stof(std::string(raw.substr(0, end)));
    } catch (...) {
        return 0.0f;
    }
}

std::string attr_after(std::string_view text, std::string_view name) {
    const std::size_t at = text.find(name);
    if (at == std::string_view::npos) return {};
    std::size_t eq = text.find('=', at + name.size());
    if (eq == std::string_view::npos) return {};
    std::size_t pos = text.find_first_of("\"'", eq);
    if (pos == std::string_view::npos) return {};
    const char quote = text[pos];
    const std::size_t start = pos + 1;
    const std::size_t close = text.find(quote, start);
    if (close == std::string_view::npos) return {};
    return std::string(text.substr(start, close - start));
}

ImageSize read_image_size(const std::string& path) {
    ImageSize size;
    std::ifstream in(path, std::ios::binary);
    if (!in) return size;

    const std::string lower = lower_ascii(path);
    if (lower.size() > 4 && lower.compare(lower.size() - 4, 4, ".svg") == 0) {
        std::ostringstream buffer;
        buffer << in.rdbuf();
        const std::string text = buffer.str();
        const std::string viewbox = attr_after(text, "viewBox");
        const std::string w = attr_after(text, "width");
        const std::string h = attr_after(text, "height");
        if (!w.empty()) size.w = svg_length(w);
        if (!h.empty()) size.h = svg_length(h);
        if (viewbox.empty()) return size;
        std::vector<std::string> parts;
        std::string token;
        for (char c : viewbox) {
            if (c == ' ' || c == ',') {
                if (!token.empty()) parts.push_back(token);
                token.clear();
            } else {
                token += c;
            }
        }
        if (!token.empty()) parts.push_back(token);
        if (parts.size() == 4) {
            if (size.w <= 0.0f) size.w = svg_length(parts[2]);
            if (size.h <= 0.0f) size.h = svg_length(parts[3]);
        }
        return size;
    }

    unsigned char header[32] = {};
    in.read(reinterpret_cast<char*>(header), sizeof(header));
    const auto be32 = [](const unsigned char* p) {
        return (std::uint32_t(p[0]) << 24) | (std::uint32_t(p[1]) << 16) |
               (std::uint32_t(p[2]) << 8) | std::uint32_t(p[3]);
    };
    const auto le16 = [](const unsigned char* p) {
        return std::uint32_t(p[0]) | (std::uint32_t(p[1]) << 8);
    };
    if (header[0] == 0x89 && header[1] == 'P' && header[2] == 'N' && header[3] == 'G') {
        size.w = float(be32(header + 16));
        size.h = float(be32(header + 20));
        return size;
    }
    if (header[0] == 'G' && header[1] == 'I' && header[2] == 'F') {
        size.w = float(le16(header + 6));
        size.h = float(le16(header + 8));
        return size;
    }
    if (header[0] == 0xFF && header[1] == 0xD8) {  // JPEG
        in.clear();
        in.seekg(2);
        while (in) {
            int marker = in.get();
            if (marker != 0xFF) continue;
            int type = in.get();
            while (type == 0xFF) type = in.get();
            if (type == 0xD8 || type == 0xD9 || (type >= 0xD0 && type <= 0xD7)) continue;
            int hi = in.get();
            int lo = in.get();
            if (hi < 0 || lo < 0) break;
            const int length = (hi << 8) | lo;
            if ((type >= 0xC0 && type <= 0xC3) || (type >= 0xC5 && type <= 0xC7) ||
                (type >= 0xC9 && type <= 0xCB) || (type >= 0xCD && type <= 0xCF)) {
                in.get();  // precision
                int h1 = in.get();
                int h2 = in.get();
                int w1 = in.get();
                int w2 = in.get();
                size.h = float((h1 << 8) | h2);
                size.w = float((w1 << 8) | w2);
                return size;
            }
            in.seekg(length - 2, std::ios::cur);
        }
    }
    return size;
}

std::string local_image_path(const IRNode& node) {
    for (const auto& [key, value] : node.attrs) {
        if (key == "src" && !value.empty()) return value;
    }
    const auto background = node.styles.find("background-image");
    if (background != node.styles.end() && background->second.kind == Val::Kind::Keyword) {
        const std::string& raw = background->second.keyword;
        const std::size_t open = raw.find("url(");
        const std::size_t close = raw.find(')', open);
        if (open != std::string::npos && close != std::string::npos) {
            std::string path = trim(raw.substr(open + 4, close - open - 4));
            if (path.size() >= 2 && (path.front() == '"' || path.front() == '\'') &&
                path.back() == path.front()) {
                path = path.substr(1, path.size() - 2);
            }
            return path;
        }
    }
    return {};
}

void size_images(IRNode& node) {
    const std::string path = local_image_path(node);
    if (!path.empty()) {
        std::error_code error;
        if (std::filesystem::is_regular_file(path, error)) {
            const ImageSize size = read_image_size(path);
            if (size.ok()) {
                auto width = node.styles.find("width");
                auto height = node.styles.find("height");
                const bool w_auto = width == node.styles.end() ||
                                    width->second.is_keyword("auto") ||
                                    width->second.kind == Val::Kind::None;
                const bool h_auto = height == node.styles.end() ||
                                    height->second.is_keyword("auto") ||
                                    height->second.kind == Val::Kind::None;
                if (w_auto && h_auto) {
                    node.styles["width"] = Val{Val::Kind::Px, {}, size.w, {}};
                    node.styles["height"] = Val{Val::Kind::Px, {}, size.h, {}};
                } else if (!w_auto && h_auto) {
                    if (width->second.kind == Val::Kind::Px) {
                        node.styles["height"] = Val{
                            Val::Kind::Px, {}, width->second.number * size.h / size.w, {}};
                    } else if (width->second.kind == Val::Kind::Percent) {
                        node.styles["aspect-ratio"] =
                            Val{Val::Kind::Number, {}, size.w / size.h, {}};
                    }
                } else if (w_auto && !h_auto && height->second.kind == Val::Kind::Px) {
                    node.styles["width"] = Val{
                        Val::Kind::Px, {}, height->second.number * size.w / size.h, {}};
                } else if (!w_auto && !h_auto && height->second.kind == Val::Kind::Percent &&
                           height->second.number >= 99.0f) {
                    // width/height:100% inside an auto-height box: the browser
                    // falls back to the intrinsic aspect ratio, not zero.
                    node.styles.erase("height");
                    node.styles["aspect-ratio"] =
                        Val{Val::Kind::Number, {}, size.w / size.h, {}};
                }
            }
        }
    }
    for (IRNode& child : node.children) size_images(child);
}

} // namespace

void apply_image_intrinsics(IRNode& root) { size_images(root); }

} // namespace bamboo::port
