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

// TeX -> Unicode. Not a typesetter: it maps the commands people write in
// notes (Greek, operators, arrows, sets, ^/_ scripts, \frac, \sqrt, \mathbb,
// accents) to the characters a text run can show, which covers most inline
// math in documentation and chat. Complex layouts (matrices, big operators
// with limits) degrade to a readable linear form.

#include <bamboo/components/markdown/MarkdownApi.hpp>

#include <string>
#include <string_view>
#include <algorithm>

namespace bamboo::markdown {

namespace {

struct Sym {
    std::string_view name;
    std::string_view out;
};

constexpr Sym kSymbols[] = {
    {"alpha", "α"}, {"beta", "β"}, {"gamma", "γ"}, {"delta", "δ"}, {"epsilon", "ε"},
    {"varepsilon", "ε"}, {"zeta", "ζ"}, {"eta", "η"}, {"theta", "θ"}, {"vartheta", "ϑ"},
    {"iota", "ι"}, {"kappa", "κ"}, {"lambda", "λ"}, {"mu", "μ"}, {"nu", "ν"}, {"xi", "ξ"},
    {"pi", "π"}, {"varpi", "ϖ"}, {"rho", "ρ"}, {"sigma", "σ"}, {"varsigma", "ς"}, {"tau", "τ"},
    {"upsilon", "υ"}, {"phi", "φ"}, {"varphi", "φ"}, {"chi", "χ"}, {"psi", "ψ"}, {"omega", "ω"},
    {"Gamma", "Γ"}, {"Delta", "Δ"}, {"Theta", "Θ"}, {"Lambda", "Λ"}, {"Xi", "Ξ"}, {"Pi", "Π"},
    {"Sigma", "Σ"}, {"Upsilon", "Υ"}, {"Phi", "Φ"}, {"Psi", "Ψ"}, {"Omega", "Ω"},
    {"times", "×"}, {"cdot", "·"}, {"div", "÷"}, {"pm", "±"}, {"mp", "∓"}, {"ast", "∗"},
    {"star", "⋆"}, {"circ", "∘"}, {"bullet", "•"}, {"oplus", "⊕"}, {"otimes", "⊗"},
    {"leq", "≤"}, {"le", "≤"}, {"geq", "≥"}, {"ge", "≥"}, {"neq", "≠"}, {"ne", "≠"},
    {"approx", "≈"}, {"equiv", "≡"}, {"sim", "∼"}, {"simeq", "≃"}, {"cong", "≅"},
    {"propto", "∝"}, {"ll", "≪"}, {"gg", "≫"}, {"prec", "≺"}, {"succ", "≻"},
    {"infty", "∞"}, {"partial", "∂"}, {"nabla", "∇"}, {"sum", "∑"}, {"prod", "∏"},
    {"coprod", "∐"}, {"int", "∫"}, {"iint", "∬"}, {"iiint", "∭"}, {"oint", "∮"},
    {"in", "∈"}, {"notin", "∉"}, {"ni", "∋"}, {"subset", "⊂"}, {"subseteq", "⊆"},
    {"supset", "⊃"}, {"supseteq", "⊇"}, {"cup", "∪"}, {"cap", "∩"}, {"setminus", "∖"},
    {"emptyset", "∅"}, {"varnothing", "∅"}, {"forall", "∀"}, {"exists", "∃"}, {"nexists", "∄"},
    {"neg", "¬"}, {"lnot", "¬"}, {"land", "∧"}, {"wedge", "∧"}, {"lor", "∨"}, {"vee", "∨"},
    {"to", "→"}, {"rightarrow", "→"}, {"leftarrow", "←"}, {"gets", "←"}, {"Rightarrow", "⇒"},
    {"Leftarrow", "⇐"}, {"implies", "⇒"}, {"iff", "⇔"}, {"Leftrightarrow", "⇔"},
    {"leftrightarrow", "↔"}, {"mapsto", "↦"}, {"uparrow", "↑"}, {"downarrow", "↓"},
    {"longrightarrow", "⟶"}, {"longleftarrow", "⟵"}, {"ldots", "…"}, {"cdots", "⋯"},
    {"dots", "…"}, {"vdots", "⋮"}, {"ddots", "⋱"}, {"degree", "°"}, {"angle", "∠"},
    {"perp", "⊥"}, {"parallel", "∥"}, {"mid", "∣"}, {"hbar", "ℏ"}, {"ell", "ℓ"},
    {"Re", "ℜ"}, {"Im", "ℑ"}, {"aleph", "ℵ"}, {"wp", "℘"}, {"langle", "⟨"}, {"rangle", "⟩"},
    {"lfloor", "⌊"}, {"rfloor", "⌋"}, {"lceil", "⌈"}, {"rceil", "⌉"}, {"lvert", "|"},
    {"rvert", "|"}, {"vert", "|"}, {"Vert", "‖"}, {"|", "‖"}, {"therefore", "∴"},
    {"because", "∵"}, {"top", "⊤"}, {"bot", "⊥"}, {"vdash", "⊢"}, {"models", "⊨"},
    {"quad", "  "}, {"qquad", "    "}, {",", " "}, {";", " "}, {":", " "}, {"!", ""},
    {" ", " "}, {"{", "{"}, {"}", "}"}, {"%", "%"}, {"$", "$"}, {"#", "#"}, {"&", "&"},
    {"_", "_"}, {"\\", "\n"}, {"left", ""}, {"right", ""}, {"big", ""}, {"Big", ""},
    {"bigg", ""}, {"Bigg", ""}, {"displaystyle", ""}, {"textstyle", ""}, {"limits", ""},
    {"nolimits", ""}, {"prime", "′"}, {"dagger", "†"}, {"square", "□"}, {"triangle", "△"},
    {"checkmark", "✓"}, {"sqrt", "√"},
};

constexpr std::string_view kFunctions[] = {
    "sin", "cos", "tan", "cot", "sec", "csc", "arcsin", "arccos", "arctan", "sinh", "cosh",
    "tanh", "log", "ln", "lg", "exp", "lim", "max", "min", "sup", "inf", "det", "dim", "ker",
    "deg", "gcd", "arg", "Pr", "mod", "bmod",
};

std::string_view super_of(char c) {
    switch (c) {
        case '0': return "⁰"; case '1': return "¹"; case '2': return "²"; case '3': return "³";
        case '4': return "⁴"; case '5': return "⁵"; case '6': return "⁶"; case '7': return "⁷";
        case '8': return "⁸"; case '9': return "⁹"; case '+': return "⁺"; case '-': return "⁻";
        case '=': return "⁼"; case '(': return "⁽"; case ')': return "⁾"; case 'n': return "ⁿ";
        case 'i': return "ⁱ"; case 'a': return "ᵃ"; case 'b': return "ᵇ"; case 'c': return "ᶜ";
        case 'd': return "ᵈ"; case 'e': return "ᵉ"; case 'f': return "ᶠ"; case 'g': return "ᵍ";
        case 'h': return "ʰ"; case 'j': return "ʲ"; case 'k': return "ᵏ"; case 'l': return "ˡ";
        case 'm': return "ᵐ"; case 'o': return "ᵒ"; case 'p': return "ᵖ"; case 'r': return "ʳ";
        case 's': return "ˢ"; case 't': return "ᵗ"; case 'u': return "ᵘ"; case 'v': return "ᵛ";
        case 'w': return "ʷ"; case 'x': return "ˣ"; case 'y': return "ʸ"; case 'z': return "ᶻ";
        case 'T': return "ᵀ"; case ' ': return " ";
        default: return {};
    }
}

std::string_view sub_of(char c) {
    switch (c) {
        case '0': return "₀"; case '1': return "₁"; case '2': return "₂"; case '3': return "₃";
        case '4': return "₄"; case '5': return "₅"; case '6': return "₆"; case '7': return "₇";
        case '8': return "₈"; case '9': return "₉"; case '+': return "₊"; case '-': return "₋";
        case '=': return "₌"; case '(': return "₍"; case ')': return "₎"; case 'a': return "ₐ";
        case 'e': return "ₑ"; case 'h': return "ₕ"; case 'i': return "ᵢ"; case 'j': return "ⱼ";
        case 'k': return "ₖ"; case 'l': return "ₗ"; case 'm': return "ₘ"; case 'n': return "ₙ";
        case 'o': return "ₒ"; case 'p': return "ₚ"; case 'r': return "ᵣ"; case 's': return "ₛ";
        case 't': return "ₜ"; case 'u': return "ᵤ"; case 'v': return "ᵥ"; case 'x': return "ₓ";
        case ' ': return " ";
        default: return {};
    }
}

std::string_view blackboard(char c) {
    switch (c) {
        case 'R': return "ℝ"; case 'N': return "ℕ"; case 'Z': return "ℤ"; case 'Q': return "ℚ";
        case 'C': return "ℂ"; case 'P': return "ℙ"; case 'H': return "ℍ"; case 'E': return "𝔼";
        case '1': return "𝟙";
        default: return {};
    }
}

class Tex {
public:
    explicit Tex(std::string_view s) : m_s(s) {}

    struct DepthGuard {
        int& depth;
        explicit DepthGuard(int& d) : depth(d) { ++depth; }
        ~DepthGuard() { --depth; }
    };

    std::string expr(char stop = '\0') {
        if (m_depth >= 64) {
            while (m_i < m_s.size() && (stop == '\0' || m_s[m_i] != stop)) ++m_i;
            if (m_i < m_s.size()) ++m_i;
            return {};
        }
        DepthGuard guard(m_depth);
        std::string out;
        while (m_i < m_s.size()) {
            const char c = m_s[m_i];
            if (c == stop) {
                ++m_i;
                return out;
            }
            out += atom_with_scripts();
        }
        return out;
    }

private:
    std::string_view m_s;
    size_t m_i = 0;
    int m_depth = 0;

    std::string atom_with_scripts() {
        std::string base = atom();
        while (m_i < m_s.size() && (m_s[m_i] == '^' || m_s[m_i] == '_')) {
            const bool sup = m_s[m_i] == '^';
            ++m_i;
            const std::string arg = atom();
            base += script(arg, sup);
        }
        return base;
    }

    static std::string script(const std::string& arg, bool sup) {
        std::string out;
        for (char c : arg) {
            const std::string_view m = sup ? super_of(c) : sub_of(c);
            if (m.empty()) {
                // Not representable as Unicode scripts: a linear form.
                if (sup && arg == "′") return arg;
                if (arg.size() == 1 || (arg.size() <= 4 && static_cast<unsigned char>(arg[0]) >= 0x80)) {
                    return std::string(sup ? "^" : "_") + arg;
                }
                return std::string(sup ? "^(" : "_(") + arg + ")";
            }
            out += m;
        }
        return out;
    }

    std::string group() {
        // Argument in braces, or a single token.
        while (m_i < m_s.size() && m_s[m_i] == ' ') ++m_i;
        if (m_i < m_s.size() && m_s[m_i] == '{') {
            ++m_i;
            return expr('}');
        }
        return atom();
    }

    std::string atom() {
        if (m_i >= m_s.size()) return {};
        const char c = m_s[m_i];
        if (c == '{') {
            ++m_i;
            return expr('}');
        }
        if (c == '}') {
            ++m_i;
            return {};
        }
        if (c == '\\') return command();
        if (c == '\n' || c == '\t') {
            ++m_i;
            return " ";
        }
        if (c == '&') {
            ++m_i;
            return "  ";
        }
        // One UTF-8 character.
        size_t len = 1;
        const unsigned char u = static_cast<unsigned char>(c);
        if (u >= 0xF0) len = 4;
        else if (u >= 0xE0) len = 3;
        else if (u >= 0xC0) len = 2;
        std::string out(m_s.substr(m_i, len));
        m_i += len;
        if (out == "'") return "′";
        return out;
    }

    static bool simple(const std::string& s) {
        size_t chars = 0;
        for (char c : s) {
            if ((static_cast<unsigned char>(c) & 0xC0) != 0x80) ++chars;
            if (c == ' ' || c == '+' || c == '-' || c == '/' || c == '=') return false;
        }
        return chars <= 3;
    }

    std::string command() {
        ++m_i; // backslash
        size_t b = m_i;
        if (m_i < m_s.size() && !((m_s[m_i] >= 'a' && m_s[m_i] <= 'z') || (m_s[m_i] >= 'A' && m_s[m_i] <= 'Z'))) {
            ++m_i;
        } else {
            while (m_i < m_s.size() && ((m_s[m_i] >= 'a' && m_s[m_i] <= 'z') || (m_s[m_i] >= 'A' && m_s[m_i] <= 'Z'))) ++m_i;
        }
        const std::string_view name = m_s.substr(b, m_i - b);
        if (name == "frac" || name == "dfrac" || name == "tfrac") {
            const std::string a = group();
            const std::string d = group();
            return (simple(a) ? a : "(" + a + ")") + "⁄" + (simple(d) ? d : "(" + d + ")");
        }
        if (name == "sqrt") {
            std::string index;
            if (m_i < m_s.size() && m_s[m_i] == '[') {
                ++m_i;
                index = expr(']');
            }
            const std::string arg = group();
            std::string root = index.empty() ? "√" : script(index, true) + "√";
            return root + (simple(arg) ? arg : "(" + arg + ")");
        }
        if (name == "mathbb") {
            const std::string arg = group();
            std::string out;
            for (char c : arg) {
                const std::string_view m = blackboard(c);
                out += m.empty() ? std::string(1, c) : std::string(m);
            }
            return out;
        }
        if (name == "text" || name == "mathrm" || name == "mathbf" || name == "mathit" ||
            name == "mathcal" || name == "mathsf" || name == "mathtt" || name == "operatorname" ||
            name == "textbf" || name == "textit" || name == "boldsymbol" || name == "mbox") {
            return group();
        }
        struct Accent {
            std::string_view name, mark;
        };
        static constexpr Accent kAccents[] = {
            {"hat", "\u0302"}, {"widehat", "\u0302"}, {"bar", "\u0304"}, {"overline", "\u0305"},
            {"vec", "\u20D7"}, {"dot", "\u0307"}, {"ddot", "\u0308"}, {"tilde", "\u0303"},
            {"widetilde", "\u0303"}, {"underline", "\u0332"},
        };
        for (const Accent& a : kAccents) {
            if (name == a.name) {
                const std::string arg = group();
                std::string out;
                // The combining mark goes after each base character.
                for (size_t i = 0; i < arg.size();) {
                    size_t len = 1;
                    const unsigned char u = static_cast<unsigned char>(arg[i]);
                    if (u >= 0xF0) len = 4;
                    else if (u >= 0xE0) len = 3;
                    else if (u >= 0xC0) len = 2;
                    out += arg.substr(i, len);
                    out += a.mark;
                    i += len;
                }
                return out;
            }
        }
        if (name == "begin" || name == "end") {
            group(); // environment name: matrices read row by row
            return name == "begin" ? "[" : "]";
        }
        for (std::string_view f : kFunctions) {
            if (name == f) return std::string(f) + " ";
        }
        for (const Sym& s : kSymbols) {
            if (name == s.name) return std::string(s.out);
        }
        return std::string(name);
    }
};

} // namespace

bool tex_has_structure(std::string_view tex) {
    static constexpr std::string_view kStructural[] = {
        "\\frac", "\\dfrac", "\\tfrac", "\\sqrt", "\\begin", "\\matrix",
        "\\pmatrix", "\\bmatrix", "\\vmatrix", "\\binom", "\\sum", "\\prod",
        "\\int", "\\lim", "\\overline", "\\underline", "\\hat", "\\vec"
    };
    for (std::string_view token : kStructural) {
        if (tex.find(token) != std::string_view::npos) return true;
    }
    return false;
}

std::string tex_to_unicode(std::string_view tex) {
    if (tex.size() > 65536) tex = tex.substr(0, 65536);
    std::string out = Tex(tex).expr();
    // Collapse runs of spaces the source used for readability.
    std::string clean;
    clean.reserve(out.size());
    for (char c : out) {
        if (c == ' ' && !clean.empty() && clean.back() == ' ') continue;
        clean.push_back(c);
    }
    while (!clean.empty() && clean.back() == ' ') clean.pop_back();
    while (!clean.empty() && clean.front() == ' ') clean.erase(0, 1);
    return clean;
}

} // namespace bamboo::markdown