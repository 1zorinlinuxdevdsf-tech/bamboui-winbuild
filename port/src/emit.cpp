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

#include <bamboo/port/emit.hpp>

#include <bamboo/port/css.hpp>
#include <bamboo/port/values.hpp>

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <utility>
#include <vector>

namespace bamboo::port {
namespace {

std::string quote(std::string_view text) {
    std::string out = "\"";
    for (char c : text) {
        switch (c) {
        case '\\': out += "\\\\"; break;
        case '"': out += "\\\""; break;
        case '\n': out += "\\n"; break;
        case '\t': out += "\\t"; break;
        default: out += c; break;
        }
    }
    out += '"';
    return out;
}

std::string color_expr(const Rgba& color) {
    if (color.a == 0) return "colors::transparent";
    char hex[16];
    std::snprintf(hex, sizeof(hex), "0x%02X%02X%02X", color.r, color.g, color.b);
    if (color.a == 255) {
        if (color.r == 0 && color.g == 0 && color.b == 0) return "colors::black";
        if (color.r == 255 && color.g == 255 && color.b == 255) return "colors::white";
        return std::string("rgb(") + hex + ")";
    }
    return std::string("rgba(") + hex + ", " + std::to_string(color.a) + ")";
}

std::string length_expr(const Val& value) {
    if (value.kind == Val::Kind::Px) return "px(" + format_float(value.number) + ")";
    if (value.kind == Val::Kind::Percent) return "pct(" + format_float(value.number) + ")";
    return "auto_length()";
}

struct ShadowSpec {
    float dx = 0.0f;
    float dy = 0.0f;
    float blur = 0.0f;
    float spread = 0.0f;
    Rgba color{0, 0, 0, 102};
    bool inset = false;
    bool valid = false;
};

ShadowSpec parse_shadow(std::string_view raw) {
    ShadowSpec spec;
    for (const std::string& layer : split_top_level(raw, ',')) {
        std::string text = trim(layer);
        if (text.empty() || text == "none") continue;
        if (text.find("inset") != std::string::npos) {
            spec.inset = true;
            const std::size_t at = text.find("inset");
            text.erase(at, 5);
            text = trim(text);
        }

        std::vector<std::string> tokens;
        for (const std::string& piece : split_top_level(text, ' ')) {
            const std::string token = trim(piece);
            if (!token.empty()) tokens.push_back(token);
        }

        int lengths = 0;
        for (const std::string& token : tokens) {
            if (const auto color = parse_color(token)) {
                spec.color = *color;
                continue;
            }
            if (const auto length = parse_length(token)) {
                switch (lengths) {
                case 0: spec.dx = length->value; break;
                case 1: spec.dy = length->value; break;
                case 2: spec.blur = length->value; break;
                case 3: spec.spread = length->value; break;
                default: break;
                }
                ++lengths;
            }
        }
        spec.valid = true;
        break;  // v1 ports the first shadow layer
    }
    return spec;
}

bool has_markdown(std::string_view text) {
    return text.find_first_of("*`[~<") != std::string_view::npos;
}

// text-transform only changes the glyphs, so a static port can apply it to the
// string itself.
std::string transformed(std::string text, std::string_view keyword) {
    const auto upper = [](char c) {
        return static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    };
    const auto lower = [](char c) {
        return static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    };
    if (keyword == "uppercase") {
        for (char& c : text) c = upper(c);
    } else if (keyword == "lowercase") {
        for (char& c : text) c = lower(c);
    } else if (keyword == "capitalize") {
        bool start = true;
        for (char& c : text) {
            if (std::isspace(static_cast<unsigned char>(c))) {
                start = true;
            } else if (start) {
                c = upper(c);
                start = false;
            } else {
                c = lower(c);
            }
        }
    }
    return text;
}

std::string attr_of(const IRNode& node, std::string_view name) {
    for (const auto& [key, value] : node.attrs) {
        if (key == name) return value;
    }
    return {};
}

// "1.5" -> 1.5, "1.5px" -> 1.5, anything else -> fallback.
float leading_float(std::string_view text, float fallback) {
    try {
        return std::stof(std::string(text));
    } catch (...) {
        return fallback;
    }
}

class Emitter {
public:
    Emitter(const Registry& registry, const Report& report, const EmitOptions& options)
        : m_registry(registry), m_report(report), m_options(options) {}

    std::string run(const IRNode& root) {
        write_prelude();
        m_out += "namespace ported {\n\n";
        m_out += "Element " + m_options.function_name + "(Ui& ui, Element root) {\n";
        m_out += "    (void)ui;\n";
        m_out += "\n";

        if (root.kind == IRNode::Kind::Container && root.tag != "#document") {
            write_comment(root, 1);
            emit_style(root, "root", 1);
            Rgba root_bg;
            if (own_background(root, root_bg)) m_surface = root_bg;
            if (!root.children.empty()) m_out += "\n";
            for (const IRNode& child : root.children) emit_child(child, "root", 1);
        } else {
            m_out += "    root.flex_col();\n\n";
            for (const IRNode& child : root.children) emit_child(child, "root", 1);
        }

        m_out += "    return root;\n";
        m_out += "}\n\n";
        m_out += "} // namespace ported\n";
        return m_out;
    }

private:
    // ── scaffolding ─────────────────────────────────────────────────────────

    static std::string pad(int depth) { return std::string(static_cast<std::size_t>(depth) * 4, ' '); }

    std::string next_var() { return "node_" + std::to_string(++m_counter); }

    void write_prelude() {
        m_out += "// Generated by bui --port --web --to --native\n";
        if (!m_options.source.empty()) m_out += "// Source: " + m_options.source + "\n";
        m_out += "// Coverage: " + std::to_string(m_report.mapped_count()) +
                 " declarations mapped, " + std::to_string(m_report.gap_count()) +
                 " gaps reported.\n";
        m_out += "//\n// Do not edit by hand: re-run the porter after changing the source.\n\n";
        m_out += "#include <bamboo/bamboo.hpp>\n";
        m_out += "#include <bamboo/components/text/TextMarkdown.hpp>\n\n";
        m_out += "using namespace bamboo;\n\n";
    }

    void write_comment(const IRNode& node, int depth) {
        if (node.tag.empty() || node.tag.front() == '#') return;
        std::string label = node.tag;
        bool has_class = false;
        bool has_id = false;
        for (const auto& [key, value] : node.attrs) {
            if (key == "class" && !has_class && !value.empty()) {
                label += " class=\"" + value + "\"";
                has_class = true;
            } else if (key == "id" && !has_id && !value.empty()) {
                label += " id=\"" + value + "\"";
                has_id = true;
            }
        }
        m_out += pad(depth) + "// <" + label + ">\n";
    }

    void write_chain(const std::string& var, const std::vector<std::string>& calls, int depth) {
        if (calls.empty()) return;
        std::string joined;
        for (const std::string& call : calls) joined += call;
        const std::string indent = pad(depth);
        if (indent.size() + var.size() + joined.size() + 2 <= 96) {
            m_out += indent + var + joined + ";\n";
            return;
        }
        m_out += indent + var + "\n";
        for (std::size_t i = 0; i < calls.size(); ++i) {
            m_out += indent + "    " + calls[i];
            m_out += (i + 1 == calls.size()) ? ";\n" : "\n";
        }
    }

    // ── styles ──────────────────────────────────────────────────────────────

    const Val* get(const IRNode& node, std::string_view prop) const {
        const auto it = node.styles.find(prop);
        return it == node.styles.end() ? nullptr : &it->second;
    }

    static bool same_number(const Val* a, const Val* b) {
        if (a == nullptr || b == nullptr) return false;
        if (a->kind != b->kind) return false;
        if (a->kind != Val::Kind::Px && a->kind != Val::Kind::Percent &&
            a->kind != Val::Kind::Number) {
            return false;
        }
        return a->number == b->number;
    }

    std::string direction_call(const IRNode& node) const {
        if (node.tag == kSpacerTag) return "";
        if (node.tag == kInlineRunTag) return ".flex().wrap()";
        // A row of float siblings keeps its natural height: floats do not
        // stretch to the line box they sit in.
        if (node.float_layout) {
            return ".flex().wrap().items(Align::Start)";
        }
        const Val* display = get(node, "display");
        // Grid has no layout of its own: a wrapping row whose items were sized
        // from the tracks by the pipeline is the closest flexbox equivalent.
        if (display != nullptr &&
            (display->is_keyword("grid") || display->is_keyword("inline-grid"))) {
            return ".flex().wrap()";
        }
        const bool flex = display != nullptr && (display->is_keyword("flex") ||
                                                 display->is_keyword("inline-flex"));
        const Val* direction = get(node, "flex-direction");
        const bool column = direction != nullptr && (direction->keyword == "column" ||
                                                     direction->keyword == "column-reverse");
        if (flex && !column) return ".flex()";
        // Some HTML groups lay their children on one row even when the
        // children are inline-level (a form fieldset with input + button).
        // The role is registry data, not a tag check.
        if (const TagEntry* entry = m_registry.tag(node.tag);
            entry != nullptr && entry->has_role("row_nowrap")) {
            return ".flex()";
        }
        if (node.inline_flow && !(display && display->is_keyword("block"))) {
            return ".flex().wrap()";
        }
        return ".flex_col()";
    }

    // One CSS property -> one Element call, driven by the registry: `method`
    // is the mutator, `arg` says how the value becomes its argument and
    // `enum_name` names the C++ enum a keyword maps into. Adding a property is
    // a data row, not a new branch here.
    std::string fragment(std::string_view prop, const Val& value) const {
        const PropEntry* entry = m_registry.prop(prop);
        if (entry == nullptr) return "";

        if (!entry->special.empty()) {
            const std::string& special = entry->special;
            if (special == "flex-wrap") {
                return (value.keyword == "wrap" || value.keyword == "wrap-reverse")
                           ? ".wrap()"
                           : "";
            }
            if (special == "position") {
                // fixed/sticky have no equivalent; anchored absolute is the
                // closest paint and the pipeline reports the approximation.
                if (value.is_keyword("absolute") || value.is_keyword("fixed") ||
                    value.is_keyword("sticky")) {
                    return ".absolute()";
                }
                return "";
            }
            if (special == "white-space") {
                return (value.keyword == "nowrap" || value.keyword == "pre")
                           ? ".text_wrap(TextWrap::NoWrap)"
                           : "";
            }
            if (special == "text-wrap") {
                if (value.keyword == "balance" || value.keyword == "pretty" ||
                    value.keyword == "stable") {
                    return ".text_wrap(TextWrap::Balance)";
                }
                return "";
            }
            if (special == "text-overflow") {
                return value.keyword == "ellipsis" ? ".ellipsis()" : "";
            }
            if (special == "gradient" || special == "background-image") {
                // url(...) with a local file paints it as a background image.
                if (!value.keyword.empty() && value.keyword.rfind("url(", 0) == 0) {
                    std::string path = value.keyword.substr(4);
                    if (const std::size_t close = path.rfind(')'); close != std::string::npos) {
                        path.resize(close);
                    }
                    path = trim(path);
                    if (!path.empty() && (path.front() == '"' || path.front() == '\'')) {
                        path = path.substr(1, path.size() - 2);
                    }
                    if (path.rfind("http://", 0) == 0 || path.rfind("https://", 0) == 0 ||
                        path.rfind("//", 0) == 0) {
                        return "";  // remote asset that was not downloaded
                    }
                    return ".image_path(" + quote(path) + ").image_fit(ImageFit::Cover)";
                }
                return gradient_call(value);
            }
            if (special == "transform") {
                return transform_calls(value.keyword);
            }
            if (special == "box-shadow") {
                if (value.is_keyword("none")) return "";
                const ShadowSpec shadow = parse_shadow(value.keyword);
                if (!shadow.valid) return "";
                // `inset 0 0 0 Npx color` is a hairline ring: a border is the
                // exact flexbox equivalent and keeps the rounded corners.
                if (shadow.inset && shadow.dx == 0.0f && shadow.dy == 0.0f &&
                    shadow.blur == 0.0f && shadow.spread > 0.0f) {
                    return ".border(" + format_float(shadow.spread) + ", " +
                           color_expr(shadow.color) + ")";
                }
                return ".shadow(ShadowLayer{.dx = " + format_float(shadow.dx) +
                       ", .dy = " + format_float(shadow.dy) +
                       ", .blur = " + format_float(shadow.blur) +
                       ", .spread = " + format_float(shadow.spread) +
                       ", .color = " + color_expr(shadow.color) + "})";
            }
            // display, flex-direction, margin, border*, box-sizing,
            // list-marker, font-style: emitted by build_calls or deliberately
            // not painted as their own node.
            return "";
        }

        if (entry->method.empty()) return "";

        std::string inner;
        if (!entry->enum_name.empty()) {
            const std::string member = m_registry.map_value(prop, value.keyword, false);
            if (member.empty()) return "";
            inner = entry->enum_name + "::" + member;
        } else if (entry->arg == "length") {
            if (!value.is_length()) return "";
            inner = length_expr(value);
        } else if (entry->arg == "float_px" || entry->arg == "number") {
            if (value.kind != Val::Kind::Px && value.kind != Val::Kind::Number) return "";
            inner = format_float(value.number);
        } else if (entry->arg == "int") {
            if (value.kind != Val::Kind::Number) return "";
            inner = std::to_string(static_cast<int>(value.number));
        } else if (entry->arg == "color") {
            if (!value.is_color()) return "";
            // transparent is the default; emitting it only adds noise.
            if (prop == "background-color" && value.color.transparent()) return "";
            inner = color_expr(value.color);
        } else {
            return "";
        }
        return "." + entry->method + "(" + inner + ")";
    }

    // linear-gradient(a, b) is exactly the two-stop gradient BamboUI paints.
    // Directions are translated from CSS (0deg = to top) to the renderer's
    // angle space (0 = left to right, 90 = top to bottom).
    static std::string gradient_call(const Val& value) {
        const std::string& raw = value.keyword;
        const std::size_t open = raw.find('(');
        const std::size_t close = raw.rfind(')');
        if (open == std::string::npos || close == std::string::npos || close <= open) return "";
        if (lower_ascii(trim(raw.substr(0, open))) != "linear-gradient") return "";
        std::vector<std::string> parts;
        for (const std::string& part :
             split_top_level(raw.substr(open + 1, close - open - 1), ',')) {
            const std::string piece = trim(part);
            if (!piece.empty()) parts.push_back(piece);
        }
        if (parts.size() < 2) return "";

        float angle = 90.0f;  // CSS default: to bottom
        std::size_t first_stop = 0;
        const std::string direction = lower_ascii(parts.front());
        if (direction.rfind("to ", 0) == 0) {
            if (direction.find("right") != std::string::npos) angle = 0.0f;
            else if (direction.find("left") != std::string::npos) angle = 180.0f;
            else if (direction.find("top") != std::string::npos) angle = 270.0f;
            first_stop = 1;
        } else if (direction.find("deg") != std::string::npos) {
            angle = static_cast<float>(std::atof(direction.c_str()) - 90.0);
            while (angle < 0.0f) angle += 360.0f;
            while (angle >= 360.0f) angle -= 360.0f;
            first_stop = 1;
        }

        std::vector<Rgba> stops;
        for (std::size_t i = first_stop; i < parts.size(); ++i) {
            for (const std::string& token : split_top_level(parts[i], ' ')) {
                if (const auto color = parse_color(trim(token))) {
                    stops.push_back(*color);
                    break;
                }
            }
        }
        if (stops.size() < 2) return "";
        return ".bg_gradient(" + color_expr(stops[0]) + ", " + color_expr(stops[1]) + ", " +
               format_float(angle) + ")";
    }

    // translate() and scale() are paint-only offsets/scales in BamboUI, which
    // is exactly what a CSS transform does (it never reflows). rotate, skew and
    // matrix have no equivalent and are dropped.
    static std::string transform_calls(const std::string& raw) {
        float dx = 0.0f;
        float dy = 0.0f;
        float pct_x = 0.0f;
        float pct_y = 0.0f;
        float scale = 1.0f;
        bool has_translate = false;
        bool has_pct = false;
        bool has_scale = false;

        std::size_t i = 0;
        while (i < raw.size()) {
            while (i < raw.size() && (std::isspace(static_cast<unsigned char>(raw[i])) ||
                                     raw[i] == ',')) {
                ++i;
            }
            const std::size_t name_start = i;
            while (i < raw.size() &&
                   (std::isalpha(static_cast<unsigned char>(raw[i])) || raw[i] == '-')) {
                ++i;
            }
            const std::string name = lower_ascii(raw.substr(name_start, i - name_start));
            if (name.empty()) {
                ++i;
                continue;
            }
            while (i < raw.size() && std::isspace(static_cast<unsigned char>(raw[i]))) ++i;
            if (i >= raw.size() || raw[i] != '(') continue;
            const std::size_t open = i;
            int depth = 0;
            std::size_t close = i;
            for (; i < raw.size(); ++i) {
                if (raw[i] == '(') ++depth;
                else if (raw[i] == ')') {
                    --depth;
                    if (depth == 0) {
                        close = i;
                        break;
                    }
                }
            }
            if (i >= raw.size()) break;

            std::vector<std::string> parts;
            for (const std::string& piece : split_top_level(raw.substr(open + 1, close - open - 1), ',')) {
                const std::string token = trim(piece);
                if (!token.empty()) parts.push_back(token);
            }
            const auto axis = [](const std::string& text, float& px, float& pct) -> bool {
                const auto length = parse_length(text);
                if (!length) return false;
                if (length->unit == "%") {
                    pct += length->value;
                    return true;
                }
                px += length->value;
                return true;
            };
            if ((name == "translate" || name == "translate3d") && !parts.empty()) {
                const bool ok = axis(parts[0], dx, pct_x);
                if (ok) has_translate = true;
                if (parts.size() > 1 && axis(parts[1], dy, pct_y)) has_translate = true;
            } else if (name == "translatex" && !parts.empty()) {
                if (axis(parts[0], dx, pct_x)) has_translate = true;
            } else if (name == "translatey" && !parts.empty()) {
                if (axis(parts[0], dy, pct_y)) has_translate = true;
            } else if (name == "scale" && !parts.empty()) {
                scale *= leading_float(parts[0], 1.0f);
                has_scale = true;
            } else if (name == "scalex" && !parts.empty()) {
                scale *= leading_float(parts[0], 1.0f);
                has_scale = true;
            } else if (name == "scaley" && !parts.empty()) {
                scale *= leading_float(parts[0], 1.0f);
                has_scale = true;
            }
            i = close + 1;
        }

        if (pct_x != 0.0f || pct_y != 0.0f) has_pct = true;
        std::string out;
        if (has_translate && (dx != 0.0f || dy != 0.0f)) {
            out += ".anim_offset(" + format_float(dx) + ", " + format_float(dy) + ")";
        }
        if (has_pct) {
            out += ".translate_pct(" + format_float(pct_x) + ", " + format_float(pct_y) + ")";
        }
        if (has_scale && scale != 1.0f) {
            out += ".anim_scale(" + format_float(scale) + ")";
        }
        return out;
    }

    std::vector<std::string> build_calls(const IRNode& node, std::vector<std::string>& posts,
                                         const std::string& var) const {
        std::vector<std::string> calls;
        if (node.kind != IRNode::Kind::Text) calls.push_back(direction_call(node));

        // Padding: one call when symmetric, per-edge otherwise.
        const Val* pt = get(node, "padding-top");
        const Val* pr = get(node, "padding-right");
        const Val* pb = get(node, "padding-bottom");
        const Val* pl = get(node, "padding-left");
        if (same_number(pt, pr) && same_number(pt, pb) && same_number(pt, pl)) {
            if (pt->number != 0.0f) calls.push_back(".p(" + format_float(pt->number) + ")");
        } else if (same_number(pt, pb) && same_number(pl, pr)) {
            if (pl && pl->number != 0.0f) calls.push_back(".px(" + format_float(pl->number) + ")");
            if (pt && pt->number != 0.0f) calls.push_back(".py(" + format_float(pt->number) + ")");
        } else {
            if (pt && pt->number != 0.0f) calls.push_back(".pt(" + format_float(pt->number) + ")");
            if (pr && pr->number != 0.0f) calls.push_back(".pr(" + format_float(pr->number) + ")");
            if (pb && pb->number != 0.0f) calls.push_back(".pb(" + format_float(pb->number) + ")");
            if (pl && pl->number != 0.0f) calls.push_back(".pl(" + format_float(pl->number) + ")");
        }

        // Margin has only m/mx/my in the core API.
        const auto is_auto = [](const Val* value) {
            return value != nullptr && value->is_keyword("auto");
        };
        const Val* mt = get(node, "margin-top");
        const Val* mr = get(node, "margin-right");
        const Val* mb = get(node, "margin-bottom");
        const Val* ml = get(node, "margin-left");

        // Both horizontal margins auto is how CSS centers a bounded block; in
        // a flex column that is cross-axis alignment, not a margin. One auto
        // margin pins the box to the opposite edge, and vertical auto
        // margins resolve to zero.
        const bool ml_auto = is_auto(ml);
        const bool mr_auto = is_auto(mr);
        if (ml_auto || mr_auto) {
            const char* align = (ml_auto && mr_auto) ? "Center" : (ml_auto ? "End" : "Start");
            posts.push_back(var + ".style().align_self = Align::" + align + ";");
            // A block with auto margins fills the available width up to its
            // max-width. Making that width explicit is also what lets the core
            // measure wrapped text at the final width instead of at the
            // uncapped parent width.
            if (ml_auto && mr_auto && get(node, "width") == nullptr &&
                get(node, "max-width") != nullptr) {
                calls.push_back(".w(pct(100))");
            }
        }
        const Val* mt_box = is_auto(mt) ? nullptr : mt;
        const Val* mr_box = mr_auto ? nullptr : mr;
        const Val* mb_box = is_auto(mb) ? nullptr : mb;
        const Val* ml_box = ml_auto ? nullptr : ml;

        if (same_number(mt_box, mr_box) && same_number(mt_box, mb_box) &&
            same_number(mt_box, ml_box)) {
            if (mt_box->number != 0.0f)
                calls.push_back(".m(" + format_float(mt_box->number) + ")");
        } else if (same_number(mt_box, mb_box) && same_number(ml_box, mr_box)) {
            if (mt_box->number != 0.0f)
                calls.push_back(".my(" + format_float(mt_box->number) + ")");
            if (ml_box->number != 0.0f)
                calls.push_back(".mx(" + format_float(ml_box->number) + ")");
        } else {
            // A single edge has no mutator, but the Style field is exact.
            if (mt_box)
                posts.push_back(var + ".style().margin.top = " + format_float(mt_box->number) + ";");
            if (mr_box)
                posts.push_back(var + ".style().margin.right = " + format_float(mr_box->number) + ";");
            if (mb_box)
                posts.push_back(var + ".style().margin.bottom = " + format_float(mb_box->number) + ";");
            if (ml_box)
                posts.push_back(var + ".style().margin.left = " + format_float(ml_box->number) + ";");
        }

        // Border: width and color are one call in BamboUI.
        const Val* border_width = get(node, "border-width");
        const Val* border_color = get(node, "border-color");
        if (border_width && border_color) {
            calls.push_back(".border(" + format_float(border_width->number) + ", " +
                            color_expr(border_color->color) + ")");
        } else if (border_color) {
            calls.push_back(".border_color(" + color_expr(border_color->color) + ")");
        } else if (border_width && border_width->number > 0.0f) {
            // A CSS border with no color paints currentColor.
            const Val* ink = get(node, "color");
            const std::string color = (ink != nullptr && ink->is_color())
                                          ? color_expr(ink->color)
                                          : "Theme::current().border";
            calls.push_back(".border(" + format_float(border_width->number) + ", " + color + ")");
        }

        // Absolute with no offsets is not absolute: CSS keeps the box at its
        // static position, which is exactly what leaving it in the flow does.
        // Sticky is a scroll-time behavior; keeping it in flow is closer than
        // pinning it to the parent origin.
        if (const Val* position = get(node, "position")) {
            if (position->is_keyword("absolute") || position->is_keyword("fixed")) {
                const bool anchored = get(node, "top") != nullptr ||
                                      get(node, "left") != nullptr ||
                                      get(node, "right") != nullptr ||
                                      get(node, "bottom") != nullptr;
                if (anchored) calls.push_back(".absolute()");
            }
        }

        // Alignment of the node itself is a Style field, not a mutator.
        if (const Val* align_self = get(node, "align-self")) {
            const std::string member = m_registry.map_value("align-self", align_self->keyword, false);
            if (!member.empty() && member != "Auto") {
                posts.push_back(var + ".style().align_self = Align::" + member + ";");
            }
        }

        // Form controls (input/button/textarea/select) have no element
        // equivalent: they keep their natural size unless the CSS gives an
        // explicit width. In a flex column/row the default stretch would
        // make them fill the cross axis (e.g. a bare <input type="submit">).
        // A tag is a control because the registry says so.
        if (node.kind == IRNode::Kind::Component && m_registry.is_form_control(node.tag) &&
            get(node, "width") == nullptr && get(node, "max-width") == nullptr) {
            bool already_aligned = false;
            for (const auto& post : posts) {
                if (post.rfind(var + ".style().align_self = Align::", 0) == 0) {
                    already_aligned = true;
                    break;
                }
            }
            if (!already_aligned) {
                posts.push_back(var + ".style().align_self = Align::Start;");
            }
        }

        // Scroll: overflow is a per-node viewport with one axis choice. The
        // document root always scrolls, otherwise a taller port is unreachable.
        const Val* overflow = get(node, "overflow");
        const Val* overflow_x = get(node, "overflow-x");
        const Val* overflow_y = get(node, "overflow-y");
        const Val* axis_x = overflow_x != nullptr ? overflow_x : overflow;
        const Val* axis_y = overflow_y != nullptr ? overflow_y : overflow;
        const auto scrolls = [](const Val* value) {
            return value != nullptr &&
                   (value->is_keyword("auto") || value->is_keyword("scroll"));
        };
        const auto always = [](const Val* value) {
            return value != nullptr && value->is_keyword("scroll");
        };
        const bool scroll_x = scrolls(axis_x);
        const bool scroll_y = scrolls(axis_y) || node.page_root;
        if (scroll_x || scroll_y) {
            calls.push_back(".scroll_enabled(true)");
            if (scroll_x && scroll_y) {
                posts.push_back(var + ".style().scroll.axis = ScrollAxis::Both;");
            } else if (scroll_x) {
                posts.push_back(var + ".style().scroll.axis = ScrollAxis::Horizontal;");
            }
            if (always(axis_x) || always(axis_y)) {
                posts.push_back(var + ".style().scroll.mode = ScrollbarMode::Always;");
            }
        } else if ((axis_x != nullptr && axis_x->is_keyword("hidden")) ||
                   (axis_y != nullptr && axis_y->is_keyword("hidden"))) {
            calls.push_back(".clip()");
        }

        // Four equal corners are a single radius in BamboUI.
        std::vector<std::string> handled = {
            "display",          "flex-direction",    "position",     "padding-top",
            "padding-right",    "padding-bottom",    "padding-left", "margin-top",
            "margin-right",     "margin-bottom",     "margin-left",  "border-width",
            "border-color",     "align-self",        "overflow",     "overflow-x",
            "overflow-y"};

        // Text paint belongs on text nodes and components; a container only
        // propagates it through inheritance, which the IR already resolved.
        if (node.kind == IRNode::Kind::Container) {
            handled.insert(handled.end(), {"color", "font-size", "font-weight", "line-height",
                                           "letter-spacing", "text-align", "white-space"});
        }

        std::vector<std::pair<int, std::string>> ordered;
        const Val* tl = get(node, "border-top-left-radius");
        const Val* tr = get(node, "border-top-right-radius");
        const Val* br = get(node, "border-bottom-right-radius");
        const Val* bl = get(node, "border-bottom-left-radius");
        if (same_number(tl, tr) && same_number(tl, br) && same_number(tl, bl)) {
            ordered.emplace_back(37, ".rounded(" + format_float(tl->number) + ")");
            handled.insert(handled.end(), {"border-top-left-radius", "border-top-right-radius",
                                           "border-bottom-right-radius",
                                           "border-bottom-left-radius"});
        }

        // Everything else in canonical ID order: stable, diff-friendly output.
        for (const auto& [prop, value] : node.styles) {
            if (std::find(handled.begin(), handled.end(), prop) != handled.end()) continue;
            const std::string call = fragment(prop, value);
            if (call.empty()) continue;
            const PropEntry* entry = m_registry.prop(prop);
            ordered.emplace_back(entry ? entry->id : 1000, call);
        }
        std::stable_sort(ordered.begin(), ordered.end(),
                         [](const auto& a, const auto& b) { return a.first < b.first; });
        for (auto& [_, call] : ordered) calls.push_back(std::move(call));
        return calls;
    }

    std::string hover_assignment(std::string_view prop, const Val& value) const {
        if (prop == "background-color" && value.is_color()) return ".bg = " + color_expr(value.color);
        if (prop == "color" && value.is_color()) return ".text_color = " + color_expr(value.color);
        if (prop == "border-color" && value.is_color()) {
            return ".border_color = " + color_expr(value.color);
        }
        if (prop == "border-width" && value.is_number()) {
            return ".border_width = " + format_float(value.number);
        }
        if (prop == "border-radius" && value.kind == Val::Kind::Px) {
            const std::string radius = format_float(value.number);
            return ".radius = Radius4{" + radius + ", " + radius + ", " + radius + ", " + radius + "}";
        }
        if (prop == "border-top-left-radius" && value.kind == Val::Kind::Px) {
            return ".radius.tl = " + format_float(value.number);
        }
        if (prop == "border-top-right-radius" && value.kind == Val::Kind::Px) {
            return ".radius.tr = " + format_float(value.number);
        }
        if (prop == "border-bottom-right-radius" && value.kind == Val::Kind::Px) {
            return ".radius.br = " + format_float(value.number);
        }
        if (prop == "border-bottom-left-radius" && value.kind == Val::Kind::Px) {
            return ".radius.bl = " + format_float(value.number);
        }
        if (prop == "opacity" && value.is_number()) {
            return ".opacity = " + format_float(value.number);
        }
        if (prop == "font-size" && value.kind == Val::Kind::Px) {
            return ".font_size = " + format_float(value.number);
        }
        if (prop == "font-weight") {
            const std::string member = m_registry.map_value(prop, value.keyword, false);
            return member.empty() ? "" : ".font_weight = FontWeight::" + member;
        }
        if (prop == "letter-spacing" && value.kind == Val::Kind::Px) {
            return ".letter_spacing = " + format_float(value.number);
        }
        return "";
    }

    void emit_style(const IRNode& node, const std::string& var, int depth) {
        std::vector<std::string> posts;
        const std::vector<std::string> calls = build_calls(node, posts, var);
        write_chain(var, calls, depth);

        const std::string indent = pad(depth);
        for (const std::string& post : posts) m_out += indent + post + "\n";

        if (!node.hover_styles.empty()) {
            const std::string hover = var + "_hover";
            m_out += indent + "Style " + hover + " = " + var + ".style();\n";
            std::vector<std::pair<int, std::string>> assignments;
            for (const auto& [prop, value] : node.hover_styles) {
                const std::string assignment = hover_assignment(prop, value);
                if (assignment.empty()) continue;
                const PropEntry* entry = m_registry.prop(prop);
                assignments.emplace_back(entry ? entry->id : 1000, assignment);
            }
            std::stable_sort(assignments.begin(), assignments.end(),
                             [](const auto& a, const auto& b) { return a.first < b.first; });
            for (const auto& [_, assignment] : assignments) {
                m_out += indent + hover + assignment + ";\n";
            }
            m_out += indent + var + ".hover_style(" + hover + ");\n";
        }
    }

    // ── nodes ───────────────────────────────────────────────────────────────

    void emit_child(const IRNode& node, const std::string& parent_var, int depth) {
        switch (node.kind) {
        case IRNode::Kind::Text: emit_text(node, parent_var, depth); break;
        case IRNode::Kind::Component: {
            // Form controls have no element equivalent: a div cannot receive
            // typing or submit. They stay native even in elements mode, the
            // same way a browser draws its built-in controls without CSS.
            // Which tags those are is registry data.
            if (m_options.components || m_registry.is_form_control(node.tag)) {
                emit_component(node, parent_var, depth);
            } else {
                emit_component_as_elements(node, parent_var, depth);
            }
            break;
        }
        case IRNode::Kind::Container: emit_container(node, parent_var, depth); break;
        }
    }

    void emit_container(const IRNode& node, const std::string& parent_var, int depth) {
        const std::string var = next_var();
        write_comment(node, depth);
        if (node.tag == kSpacerTag) {
            m_out += pad(depth) + "Element " + var + " = spacer();\n";
            m_out += pad(depth) + parent_var + ".child(" + var + ");\n\n";
            return;
        }
        const std::string constructor =
            (node.tag == kInlineRunTag || node.inline_flow) ? "row()" : "div()";
        m_out += pad(depth) + "Element " + var + " = " + constructor + ";\n";
        emit_style(node, var, depth);
        if (!node.svg_markup.empty()) {
            m_out += pad(depth) + var + ".icon_svg(" + quote(node.svg_markup) + ");\n";
            // currentColor in the markup follows the element's CSS color.
            if (node.svg_markup.find("currentColor") != std::string::npos) {
                if (const auto color = node.styles.find("color");
                    color != node.styles.end() && color->second.kind == Val::Kind::Color) {
                    m_out += pad(depth) + var + ".icon_tint(" +
                              color_expr(color->second.color) + ");\n";
                }
            }
        }
        const Rgba previous_surface = m_surface;
        Rgba own;
        if (own_background(node, own)) m_surface = own;
        for (const IRNode& child : node.children) emit_child(child, var, depth + 1);
        m_surface = previous_surface;
        m_out += pad(depth) + parent_var + ".child(" + var + ");\n\n";
    }

    void emit_text(const IRNode& node, const std::string& parent_var, int depth) {
        const std::string var = next_var();
        std::string content = node.text;
        if (const Val* transform = get(node, "text-transform")) {
            content = transformed(std::move(content), transform->keyword);
        }
        m_out += pad(depth) + "Element " + var + " = text(" + quote(content) + ");\n";
        emit_style(node, var, depth);
        // The plain text primitive renders the string literally; inline markup
        // (links, strong, code) and italic need styled runs, which the same
        // markdown parser produces.
        const Val* font_style = get(node, "font-style");
        const bool italic = font_style != nullptr && (font_style->is_keyword("italic") ||
                                                      font_style->is_keyword("oblique"));
        if (has_markdown(content) || italic) {
            std::string weight = "FontWeight::Regular";
            if (const Val* value = get(node, "font-weight")) {
                const std::string member =
                    m_registry.map_value("font-weight", value->keyword, false);
                if (!member.empty()) weight = "FontWeight::" + member;
            }
            m_out += pad(depth) + "{\n";
            m_out += pad(depth) + "    auto runs = txt::markdown::parse(" + quote(content) +
                     ", " + weight + ");\n";
            if (italic) m_out += pad(depth) + "    for (TextRun& run : runs) run.italic = true;\n";
            m_out += pad(depth) + "    " + var + ".text_runs(std::move(runs));\n";
            m_out += pad(depth) + "}\n";
        }
        m_out += pad(depth) + parent_var + ".child(" + var + ");\n\n";
    }

    void emit_component_as_elements(const IRNode& node, const std::string& parent_var, int depth) {
        const std::string var = next_var();
        write_comment(node, depth);
        m_out += pad(depth) + "Element " + var + " = div();\n";
        emit_style(node, var, depth);
        apply_surface(node, var, depth);

        const std::string src = attr_of(node, "src");
        if (m_registry.is_image(node.tag) && !src.empty() &&
            src.rfind("http://", 0) != 0 && src.rfind("https://", 0) != 0 &&
            src.rfind("//", 0) != 0) {
            m_out += pad(depth) + var + ".image_path(" + quote(src) + ");\n";
        }

        if (!node.content.empty()) {
            const std::string text_var = next_var();
            std::vector<std::string> text_calls;
            for (const auto& [prop, value] : node.styles) {
                if (prop == "color" || prop == "font-size" || prop == "font-weight" ||
                    prop == "line-height" || prop == "letter-spacing" || prop == "text-align") {
                    const std::string call = fragment(prop, value);
                    if (!call.empty()) text_calls.push_back(call);
                }
            }
            m_out += pad(depth + 1) + "Element " + text_var + " = text(" + quote(node.content) + ");\n";
            write_chain(text_var, text_calls, depth + 1);
            m_out += pad(depth + 1) + var + ".child(" + text_var + ");\n";
        }
        m_out += pad(depth) + parent_var + ".child(" + var + ");\n\n";
    }

    // One CSS property -> one manifest prop, for the properties a component
    // declares in the registry (`component.prop`). Values stay strings because
    // Props is a string map; the component parses numbers and names itself.
    std::string component_style_arg(const PropEntry& entry, const Val& value) const {
        if (value.kind == Val::Kind::Keyword) {
            const std::string mapped =
                m_registry.map_value(entry.name, value.keyword, true);
            return mapped.empty() ? value.keyword : mapped;
        }
        if (value.kind == Val::Kind::Px || value.kind == Val::Kind::Number) {
            return format_float(value.number);
        }
        return {};
    }

    void emit_component(const IRNode& node, const std::string& parent_var, int depth) {
        const std::string var = next_var();
        write_comment(node, depth);

        std::string props;
        if (!node.content_prop.empty() && !node.content.empty()) {
            // A control's label is a line box: the whitespace the document has
            // around the text collapses away at its edges.
            props += ".set(" + quote(node.content_prop) + ", " +
                     quote(trim(node.content)) + ")";
        }
        if (const TagEntry* component = m_registry.component_for(node.tag)) {
            for (const auto& [attr, prop] : component->attrs) {
                if (prop == node.content_prop) continue;  // already set above
                const std::string value = attr_of(node, attr);
                if (!value.empty()) props += ".set(" + quote(prop) + ", " + quote(value) + ")";
            }
        }
        // CSS that the manifest exposes as a prop has to reach the component
        // *before* it builds, or its internal geometry (button centering, for
        // one) is computed from the default height and the styled one lands on
        // top of it.
        for (const auto& [prop_name, value] : node.styles) {
            const PropEntry* entry = m_registry.prop(prop_name);
            if (entry == nullptr || !entry->has_component()) continue;
            if (entry->component_prop == node.content_prop) continue;
            const std::string arg = component_style_arg(*entry, value);
            if (arg.empty()) continue;
            // Numbers go in as numbers: the manifest types are what Props
            // reads, and a numeric prop stored as a string falls back to the
            // component default.
            const bool numeric =
                value.kind == Val::Kind::Px || value.kind == Val::Kind::Number;
            props += ".set(" + quote(entry->component_prop) + ", " +
                     (numeric ? arg : quote(arg)) + ")";
        }

        m_out += pad(depth) + "Element " + var + " = ui.components().create(" +
                 quote(node.component) + ", ui";
        if (!props.empty()) m_out += ", Props{}" + props;
        m_out += ");\n";
        emit_style(node, var, depth);
        apply_surface(node, var, depth);
        m_out += pad(depth) + parent_var + ".child(" + var + ");\n\n";
    }

    // Closest opaque ancestor background. A native component with no
    // background of its own paints the theme's default (dark), but CSS
    // `background: transparent` means "show what is behind me": inherit this
    // surface explicitly so inputs on a white card stay white.
    static bool own_background(const IRNode& node, Rgba& out) {
        const auto it = node.styles.find("background-color");
        if (it == node.styles.end() || it->second.kind != Val::Kind::Color) return false;
        if (it->second.color.a == 0) return false;
        out = it->second.color;
        return true;
    }

    void apply_surface(const IRNode& node, const std::string& var, int depth) {
        if (node.kind != IRNode::Kind::Component) return;
        Rgba own;
        if (own_background(node, own)) return;
        if (m_surface.a == 0) return;
        m_out += pad(depth) + var + ".bg(" + color_expr(m_surface) + ");\n";
    }

    const Registry& m_registry;
    const Report& m_report;
    EmitOptions m_options;
    std::string m_out;
    Rgba m_surface{0, 0, 0, 0};
    int m_counter = 0;
};

} // namespace

std::string emit_cpp(const IRNode& root, const Registry& registry, const Report& report,
                     const EmitOptions& options) {
    Emitter emitter(registry, report, options);
    return emitter.run(root);
}

} // namespace bamboo::port
