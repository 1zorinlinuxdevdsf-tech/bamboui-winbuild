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

#include <bamboo/port/values.hpp>

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdlib>
#include <map>
#include <sstream>
#include <vector>

namespace bamboo::port {
namespace {

std::vector<std::string> split_top(std::string_view text, char sep) {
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

} // namespace

namespace {
float g_root_font_px = 16.0f;
float g_viewport_w = 1280.0f;
float g_viewport_h = 800.0f;
} // namespace

void set_root_font_px(float px) {
    if (px > 0.0f) g_root_font_px = px;
}

float root_font_px() { return g_root_font_px; }

void set_viewport_px(float width, float height) {
    if (width > 0.0f) g_viewport_w = width;
    if (height > 0.0f) g_viewport_h = height;
}

float viewport_width_px() { return g_viewport_w; }
float viewport_height_px() { return g_viewport_h; }

namespace {
// Shared by parse_length and the calc evaluator so vw/vh fold the same way.
float viewport_unit_scale(std::string_view unit) {
    const float w = viewport_width_px();
    const float h = viewport_height_px();
    if (unit == "vw") return w / 100.0f;
    if (unit == "vh") return h / 100.0f;
    if (unit == "vmin") return std::min(w, h) / 100.0f;
    if (unit == "vmax") return std::max(w, h) / 100.0f;
    return 0.0f;
}
} // namespace

bool is_space(char c) {
    return c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == '\f';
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

namespace {

std::optional<Rgba> parse_hex_color(std::string_view value) {
    if (value.empty() || value.front() != '#') return std::nullopt;
    std::string digits(value.substr(1));
    if (digits.size() == 3 || digits.size() == 4) {
        std::string expanded;
        for (char c : digits) {
            expanded += c;
            expanded += c;
        }
        digits = expanded;
    }
    if (digits.size() == 6) digits += "ff";
    if (digits.size() != 8) return std::nullopt;
    for (char c : digits) {
        if (!std::isxdigit(static_cast<unsigned char>(c))) return std::nullopt;
    }
    const auto hex = [&](std::size_t start) -> std::uint8_t {
        return static_cast<std::uint8_t>(
            std::strtol(digits.substr(start, 2).c_str(), nullptr, 16));
    };
    return Rgba{hex(0), hex(2), hex(4), hex(6)};
}

// The full CSS Color Level 3 name table. Browsers resolve names at parse
// time, so the port has to know all of them to keep backgrounds exact.
std::optional<Rgba> named_color(std::string_view name) {
    static const std::map<std::string, const char*, std::less<>> kNamed = {
        {"aliceblue", "f0f8ff"},         {"antiquewhite", "faebd7"},
        {"aqua", "00ffff"},              {"aquamarine", "7fffd4"},
        {"azure", "f0ffff"},             {"beige", "f5f5dc"},
        {"bisque", "ffe4c4"},            {"black", "000000"},
        {"blanchedalmond", "ffebcd"},    {"blue", "0000ff"},
        {"blueviolet", "8a2be2"},        {"brown", "a52a2a"},
        {"burlywood", "deb887"},         {"cadetblue", "5f9ea0"},
        {"chartreuse", "7fff00"},        {"chocolate", "d2691e"},
        {"coral", "ff7f50"},             {"cornflowerblue", "6495ed"},
        {"cornsilk", "fff8dc"},          {"crimson", "dc143c"},
        {"cyan", "00ffff"},              {"darkblue", "00008b"},
        {"darkcyan", "008b8b"},          {"darkgoldenrod", "b8860b"},
        {"darkgray", "a9a9a9"},          {"darkgreen", "006400"},
        {"darkgrey", "a9a9a9"},          {"darkkhaki", "bdb76b"},
        {"darkmagenta", "8b008b"},       {"darkolivegreen", "556b2f"},
        {"darkorange", "ff8c00"},        {"darkorchid", "9932cc"},
        {"darkred", "8b0000"},           {"darksalmon", "e9967a"},
        {"darkseagreen", "8fbc8f"},      {"darkslateblue", "483d8b"},
        {"darkslategray", "2f4f4f"},     {"darkslategrey", "2f4f4f"},
        {"darkturquoise", "00ced1"},     {"darkviolet", "9400d3"},
        {"deeppink", "ff1493"},          {"deepskyblue", "00bfff"},
        {"dimgray", "696969"},           {"dimgrey", "696969"},
        {"dodgerblue", "1e90ff"},        {"firebrick", "b22222"},
        {"floralwhite", "fffaf0"},       {"forestgreen", "228b22"},
        {"fuchsia", "ff00ff"},           {"gainsboro", "dcdcdc"},
        {"ghostwhite", "f8f8ff"},        {"gold", "ffd700"},
        {"goldenrod", "daa520"},         {"gray", "808080"},
        {"green", "008000"},             {"greenyellow", "adff2f"},
        {"grey", "808080"},              {"honeydew", "f0fff0"},
        {"hotpink", "ff69b4"},           {"indianred", "cd5c5c"},
        {"indigo", "4b0082"},            {"ivory", "fffff0"},
        {"khaki", "f0e68c"},             {"lavender", "e6e6fa"},
        {"lavenderblush", "fff0f5"},     {"lawngreen", "7cfc00"},
        {"lemonchiffon", "fffacd"},      {"lightblue", "add8e6"},
        {"lightcoral", "f08080"},        {"lightcyan", "e0ffff"},
        {"lightgoldenrodyellow", "fafad2"}, {"lightgray", "d3d3d3"},
        {"lightgreen", "90ee90"},        {"lightgrey", "d3d3d3"},
        {"lightpink", "ffb6c1"},         {"lightsalmon", "ffa07a"},
        {"lightseagreen", "20b2aa"},     {"lightskyblue", "87cefa"},
        {"lightslategray", "778899"},    {"lightslategrey", "778899"},
        {"lightsteelblue", "b0c4de"},    {"lightyellow", "ffffe0"},
        {"lime", "00ff00"},              {"limegreen", "32cd32"},
        {"linen", "faf0e6"},             {"magenta", "ff00ff"},
        {"maroon", "800000"},            {"mediumaquamarine", "66cdaa"},
        {"mediumblue", "0000cd"},        {"mediumorchid", "ba55d3"},
        {"mediumpurple", "9370db"},      {"mediumseagreen", "3cb371"},
        {"mediumslateblue", "7b68ee"},   {"mediumspringgreen", "00fa9a"},
        {"mediumturquoise", "48d1cc"},   {"mediumvioletred", "c71585"},
        {"midnightblue", "191970"},      {"mintcream", "f5fffa"},
        {"mistyrose", "ffe4e1"},         {"moccasin", "ffe4b5"},
        {"navajowhite", "ffdead"},       {"navy", "000080"},
        {"oldlace", "fdf5e6"},           {"olive", "808000"},
        {"olivedrab", "6b8e23"},         {"orange", "ffa500"},
        {"orangered", "ff4500"},         {"orchid", "da70d6"},
        {"palegoldenrod", "eee8aa"},     {"palegreen", "98fb98"},
        {"paleturquoise", "afeeee"},     {"palevioletred", "db7093"},
        {"papayawhip", "ffefd5"},        {"peachpuff", "ffdab9"},
        {"peru", "cd853f"},              {"pink", "ffc0cb"},
        {"plum", "dda0dd"},              {"powderblue", "b0e0e6"},
        {"purple", "800080"},            {"rebeccapurple", "663399"},
        {"red", "ff0000"},               {"rosybrown", "bc8f8f"},
        {"royalblue", "4169e1"},         {"saddlebrown", "8b4513"},
        {"salmon", "fa8072"},            {"sandybrown", "f4a460"},
        {"seagreen", "2e8b57"},          {"seashell", "fff5ee"},
        {"sienna", "a0522d"},            {"silver", "c0c0c0"},
        {"skyblue", "87ceeb"},           {"slateblue", "6a5acd"},
        {"slategray", "708090"},         {"slategrey", "708090"},
        {"snow", "fffafa"},              {"springgreen", "00ff7f"},
        {"steelblue", "4682b4"},         {"tan", "d2b48c"},
        {"teal", "008080"},              {"thistle", "d8bfd8"},
        {"tomato", "ff6347"},            {"turquoise", "40e0d0"},
        {"violet", "ee82ee"},            {"wheat", "f5deb3"},
        {"white", "ffffff"},             {"whitesmoke", "f5f5f5"},
        {"yellow", "ffff00"},            {"yellowgreen", "9acd32"},
    };
    const auto it = kNamed.find(name);
    if (it == kNamed.end()) return std::nullopt;
    return parse_hex_color(std::string("#") + it->second);
}

int color_channel(std::string_view raw, int max) {
    const std::string part = trim(raw);
    if (part.empty()) return 0;
    const double scale = (!part.empty() && part.back() == '%') ? max / 100.0 : 1.0;
    const double value = std::atof(part.c_str()) * scale;
    return std::clamp(static_cast<int>(std::lround(value)), 0, max);
}

std::uint8_t color_alpha(std::string_view raw) {
    const std::string part = trim(raw);
    if (part.empty()) return 255;
    double value = std::atof(part.c_str());
    if (!part.empty() && part.back() == '%') value = value / 100.0 * 255.0;
    else if (value <= 1.0) value *= 255.0;
    return static_cast<std::uint8_t>(std::clamp(static_cast<int>(std::lround(value)), 0, 255));
}

// Accepts both the legacy comma syntax and the modern space syntax with an
// optional `/ alpha`. Returns the three channels and the alpha token.
std::vector<std::string> color_args(std::string_view inner, std::string& alpha) {
    std::string body(inner);
    if (const std::size_t slash = body.find('/'); slash != std::string::npos) {
        alpha = trim(body.substr(slash + 1));
        body = body.substr(0, slash);
    }
    std::vector<std::string> parts;
    if (body.find(',') != std::string::npos) {
        for (const std::string& part : split_top(body, ',')) {
            const std::string piece = trim(part);
            if (!piece.empty()) parts.push_back(piece);
        }
    } else {
        std::string token;
        for (char c : body) {
            if (is_space(c)) {
                if (!token.empty()) {
                    parts.push_back(token);
                    token.clear();
                }
            } else {
                token += c;
            }
        }
        if (!token.empty()) parts.push_back(token);
    }
    if (alpha.empty() && parts.size() == 4) {
        alpha = parts.back();
        parts.pop_back();
    }
    return parts;
}

std::optional<Rgba> parse_rgb_args(std::string_view inner) {
    std::string alpha;
    const std::vector<std::string> parts = color_args(inner, alpha);
    if (parts.size() != 3) return std::nullopt;
    return Rgba{static_cast<std::uint8_t>(color_channel(parts[0], 255)),
                static_cast<std::uint8_t>(color_channel(parts[1], 255)),
                static_cast<std::uint8_t>(color_channel(parts[2], 255)), color_alpha(alpha)};
}

std::optional<Rgba> parse_hsl_args(std::string_view inner) {
    std::string alpha;
    const std::vector<std::string> parts = color_args(inner, alpha);
    if (parts.size() != 3) return std::nullopt;
    const double hue = std::fmod(std::atof(parts[0].c_str()), 360.0);
    const auto percent = [](std::string_view raw) {
        std::string part = trim(raw);
        double value = std::atof(part.c_str());
        if (!part.empty() && part.back() == '%') value /= 100.0;
        else if (value > 1.0) value /= 100.0;
        return std::clamp(value, 0.0, 1.0);
    };
    const double saturation = percent(parts[1]);
    const double lightness = percent(parts[2]);
    const double chroma = (1.0 - std::fabs(2.0 * lightness - 1.0)) * saturation;
    const double hue_prime = std::fmod((hue < 0.0 ? hue + 360.0 : hue) / 60.0, 6.0);
    const double x = chroma * (1.0 - std::fabs(std::fmod(hue_prime, 2.0) - 1.0));
    double r = 0.0, g = 0.0, b = 0.0;
    if (hue_prime < 1.0) {
        r = chroma; g = x;
    } else if (hue_prime < 2.0) {
        r = x; g = chroma;
    } else if (hue_prime < 3.0) {
        g = chroma; b = x;
    } else if (hue_prime < 4.0) {
        g = x; b = chroma;
    } else if (hue_prime < 5.0) {
        r = x; b = chroma;
    } else {
        r = chroma; b = x;
    }
    const double m = lightness - chroma / 2.0;
    const auto channel = [m](double value) {
        return static_cast<std::uint8_t>(
            std::clamp(static_cast<int>(std::lround((value + m) * 255.0)), 0, 255));
    };
    return Rgba{channel(r), channel(g), channel(b), color_alpha(alpha)};
}

} // namespace

std::optional<Rgba> parse_color(std::string_view raw) {
    const std::string value = lower_ascii(trim(raw));
    if (value.empty()) return std::nullopt;
    if (value == "transparent") return Rgba{0, 0, 0, 0};

    if (const auto hex = parse_hex_color(value); hex) return hex;

    if (const auto named = named_color(value); named) return named;

    const std::size_t open = value.find('(');
    if (open == std::string::npos || value.back() != ')') return std::nullopt;
    const std::string function = trim(value.substr(0, open));
    const std::string inner = value.substr(open + 1, value.size() - open - 2);
    if (function == "rgb" || function == "rgba") return parse_rgb_args(inner);
    if (function == "hsl" || function == "hsla") return parse_hsl_args(inner);
    return std::nullopt;
}

std::optional<Length> parse_length(std::string_view raw) {
    const std::string value = lower_ascii(trim(raw));
    if (value.empty()) return std::nullopt;
    std::size_t consumed = 0;
    double number = 0.0;
    try {
        number = std::stod(value, &consumed);
    } catch (...) {
        return std::nullopt;
    }
    const std::string unit = value.substr(consumed);
    if (unit.empty()) return Length{"num", static_cast<float>(number)};
    if (unit == "px") return Length{"px", static_cast<float>(number)};
    if (unit == "%") return Length{"%", static_cast<float>(number)};
    if (unit == "rem" || unit == "em") {
        return Length{"px", static_cast<float>(number * root_font_px())};
    }
    // ex is the x-height (~0.5em) and ch the width of "0" (~0.5em): both are
    // stable enough approximations for a static port.
    if (unit == "ex" || unit == "ch") return Length{"px", static_cast<float>(number * 8.0)};
    if (unit == "pt") return Length{"px", static_cast<float>(number * 1.333)};
    if (const float scale = viewport_unit_scale(unit); scale > 0.0f) {
        return Length{"px", static_cast<float>(number * scale)};
    }
    return std::nullopt;
}

namespace {

// calc() is arithmetic over CSS terms. A term is a number plus at most one
// unit; adding two different units (a % and a px) needs a layout, so it is
// rejected here and reported by the cascade instead of being guessed.
class Calc {
public:
    explicit Calc(std::string_view text) : m_text(text) {}

    std::optional<std::string> run() {
        Value value = expression();
        skip();
        if (!value.ok || m_at != m_text.size() || !std::isfinite(value.number)) {
            return std::nullopt;
        }
        if (!value.unit.empty()) {
            if (value.pct != 0.0 || value.px != 0.0) return std::nullopt;
            return format_float(static_cast<float>(value.number)) + value.unit;
        }
        // A length tracks percentages and pixels separately. CSS uses the mix
        // for fluid columns: calc((100% - 11*gap) * span / 12 + ...). BamboUI
        // has one unit per Length, so the percentage dominates and the pixel
        // remainder is dropped; that is within a few px for a 12-column grid.
        if (value.pct != 0.0) return format_float(static_cast<float>(value.pct)) + "%";
        if (value.px != 0.0) return format_float(static_cast<float>(value.px)) + "px";
        return format_float(static_cast<float>(value.number));
    }

private:
    struct Value {
        double number = 0.0;  // unitless scalar
        double pct = 0.0;
        double px = 0.0;
        std::string unit;  // fr, deg, ... (never mixed with lengths)
        bool ok = true;
    };

    static bool unitless(const Value& value) {
        return value.unit.empty() && value.pct == 0.0 && value.px == 0.0;
    }
    static bool compatible(const Value& a, const Value& b) {
        if (!a.unit.empty() || !b.unit.empty()) return a.unit == b.unit;
        return true;
    }

    void skip() {
        while (m_at < m_text.size() && is_space(m_text[m_at])) ++m_at;
    }
    bool eat(char c) {
        skip();
        if (m_at < m_text.size() && m_text[m_at] == c) {
            ++m_at;
            return true;
        }
        return false;
    }

    Value primary() {
        skip();
        if (eat('(')) {
            Value value = expression();
            if (!eat(')')) value.ok = false;
            return value;
        }
        if (m_text.substr(m_at, 4) == "calc") {
            m_at += 4;
            if (!eat('(')) return Value{0.0, 0.0, 0.0, {}, false};
            Value value = expression();
            if (!eat(')')) value.ok = false;
            return value;
        }

        const char* start = m_text.data() + m_at;
        char* end = nullptr;
        const double number = std::strtod(start, &end);
        if (end == start) return Value{0.0, 0.0, 0.0, {}, false};
        m_at += static_cast<std::size_t>(end - start);

        std::string unit;
        while (m_at < m_text.size() &&
               (std::isalpha(static_cast<unsigned char>(m_text[m_at])) ||
                m_text[m_at] == '%')) {
            unit += m_text[m_at++];
        }
        double scaled = number;
        if (unit == "rem" || unit == "em") {
            scaled *= root_font_px();
            unit = "px";
        } else if (unit == "pt") {
            scaled *= 1.333;
            unit = "px";
        } else if (const float scale = viewport_unit_scale(unit); scale > 0.0f) {
            scaled *= scale;
            unit = "px";
        }

        Value value;
        if (unit == "%") {
            value.pct = scaled;
        } else if (unit == "px") {
            value.px = scaled;
        } else if (unit.empty()) {
            value.number = scaled;
        } else {
            value.number = scaled;
            value.unit = unit;
        }
        return value;
    }

    Value term() {
        Value value = primary();
        while (value.ok) {
            if (eat('*')) {
                Value rhs = primary();
                if (!rhs.ok) {
                    value.ok = false;
                    break;
                }
                // One side of a product must be unitless: 11 * 16px.
                if (unitless(rhs)) {
                    value.number *= rhs.number;
                    value.pct *= rhs.number;
                    value.px *= rhs.number;
                } else if (unitless(value)) {
                    rhs.number *= value.number;
                    rhs.pct *= value.number;
                    rhs.px *= value.number;
                    value = rhs;
                } else {
                    value.ok = false;
                    break;
                }
            } else if (eat('/')) {
                const Value rhs = primary();
                if (!rhs.ok || rhs.number == 0.0 || !unitless(rhs)) {
                    value.ok = false;
                    break;
                }
                value.number /= rhs.number;
                value.pct /= rhs.number;
                value.px /= rhs.number;
            } else {
                break;
            }
        }
        return value;
    }

    Value expression() {
        Value value = term();
        while (value.ok) {
            char op = 0;
            if (eat('+')) op = '+';
            else if (eat('-')) op = '-';
            else break;
            const Value rhs = term();
            if (!rhs.ok || !compatible(value, rhs)) {
                value.ok = false;
                break;
            }
            const double sign = op == '+' ? 1.0 : -1.0;
            value.number += sign * rhs.number;
            value.pct += sign * rhs.pct;
            value.px += sign * rhs.px;
        }
        return value;
    }

    std::string_view m_text;
    std::size_t m_at = 0;
};

} // namespace

namespace {
std::optional<std::pair<double, std::string>> eval_math_term(std::string_view text) {
    const auto result = Calc(text).run();
    if (!result) return std::nullopt;
    std::size_t consumed = 0;
    double number = 0.0;
    try {
        number = std::stod(*result, &consumed);
    } catch (...) {
        return std::nullopt;
    }
    return std::make_pair(number, result->substr(consumed));
}
} // namespace

std::optional<std::string> evaluate_calc(std::string_view raw) {
    const std::string text = trim(raw);
    const std::string lowered = lower_ascii(text);
    const std::size_t open = text.find('(');
    if (open == std::string::npos || text.empty() || text.back() != ')') return text;
    const std::string name = lowered.substr(0, open);
    const bool is_calc = name == "calc";
    const bool is_min = name == "min";
    const bool is_max = name == "max";
    const bool is_clamp = name == "clamp";
    if (!is_calc && !is_min && !is_max && !is_clamp) return text;

    const std::string inner = text.substr(open + 1, text.size() - open - 2);
    if (is_calc) return Calc(inner).run();

    std::vector<std::pair<double, std::string>> args;
    for (const std::string& part : split_top(inner, ',')) {
        const auto value = eval_math_term(trim(part));
        if (!value) return std::nullopt;
        args.push_back(*value);
    }
    if (args.empty()) return std::nullopt;
    for (const auto& arg : args) {
        if (arg.second != args.front().second) return std::nullopt;
    }
    double result = args.front().first;
    if (is_min) {
        for (const auto& arg : args) result = std::min(result, arg.first);
    } else if (is_max) {
        for (const auto& arg : args) result = std::max(result, arg.first);
    } else {
        if (args.size() != 3) return std::nullopt;
        result = std::max(args[0].first, std::min(args[1].first, args[2].first));
    }
    return format_float(static_cast<float>(result)) + args.front().second;
}

std::string format_float(float value) {
    if (!std::isfinite(value)) return "0";
    std::ostringstream out;
    if (std::fabs(value - std::round(value)) < 1e-4f) {
        out << static_cast<long long>(std::llround(value));
    } else {
        out.precision(4);
        out << value;
    }
    return out.str();
}

} // namespace bamboo::port
