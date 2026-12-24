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

// Built-in code highlighting for fenced blocks. One table-driven lexer covers
// the C family, JS/TS, Rust, Go, Python, shell, SQL, Lua, shaders and more;
// JSON, YAML/TOML, HTML/XML, CSS, diff and markdown get small dedicated
// passes. Hosts with real grammars replace it with ViewProps::highlighter.

#include <bamboo/components/markdown/MarkdownApi.hpp>

#include <algorithm>
#include <cctype>
#include <string>
#include <string_view>

namespace bamboo::markdown {

namespace {

struct Lang {
    std::string_view keywords;  // space separated
    std::string_view types;
    std::string_view constants;
    std::string_view line_comment = "//";
    std::string_view line_comment2 = "";
    std::string_view block_open = "/*";
    std::string_view block_close = "*/";
    bool single_quote_strings = true;
    bool backtick_strings = false;
    bool triple_quotes = false;
    bool preprocessor = false;   // '#include' style
    bool caps_are_types = true;  // CamelCase identifiers read as types
    bool dollar_vars = false;    // shell $VAR
};

constexpr std::string_view kCKeywords =
    "auto break case const continue default do else enum extern for goto if inline register "
    "restrict return sizeof static struct switch typedef union volatile while";
constexpr std::string_view kCppKeywords =
    "alignas alignof and asm auto break case catch class concept const consteval constexpr "
    "constinit const_cast continue co_await co_return co_yield decltype default delete do "
    "dynamic_cast else enum explicit export extern final for friend goto if inline mutable "
    "namespace new noexcept not operator or override private protected public register "
    "reinterpret_cast requires return sizeof static static_assert static_cast struct switch "
    "template this thread_local throw try typedef typeid typename union using virtual "
    "volatile while co_await import module";
constexpr std::string_view kCTypes =
    "void bool char short int long float double signed unsigned size_t ssize_t int8_t int16_t "
    "int32_t int64_t uint8_t uint16_t uint32_t uint64_t wchar_t char8_t char16_t char32_t "
    "std string string_view vector map unordered_map optional unique_ptr shared_ptr array";
constexpr std::string_view kJsKeywords =
    "async await break case catch class const continue debugger default delete do else "
    "export extends finally for from function get if import in instanceof let new of return "
    "set static super switch this throw try typeof var void while with yield as interface "
    "type enum implements namespace declare readonly abstract private protected public keyof "
    "satisfies";
constexpr std::string_view kJsTypes =
    "string number boolean any unknown never object symbol bigint Promise Array Map Set Record";
constexpr std::string_view kRustKeywords =
    "as async await break const continue crate dyn else enum extern fn for if impl in let "
    "loop match mod move mut pub ref return self Self static struct super trait type unsafe "
    "use where while";
constexpr std::string_view kRustTypes =
    "i8 i16 i32 i64 i128 isize u8 u16 u32 u64 u128 usize f32 f64 bool char str String Vec "
    "Option Result Box Rc Arc HashMap";
constexpr std::string_view kGoKeywords =
    "break case chan const continue default defer else fallthrough for func go goto if "
    "import interface map package range return select struct switch type var";
constexpr std::string_view kGoTypes =
    "bool byte complex64 complex128 error float32 float64 int int8 int16 int32 int64 rune "
    "string uint uint8 uint16 uint32 uint64 uintptr any";
constexpr std::string_view kPyKeywords =
    "and as assert async await break class continue def del elif else except finally for "
    "from global if import in is lambda nonlocal not or pass raise return try while with "
    "yield match case";
constexpr std::string_view kPyTypes = "int float str bool list dict set tuple bytes object type";
constexpr std::string_view kShKeywords =
    "if then else elif fi case esac for while until do done in function return local export "
    "readonly declare unset shift break continue exit source alias echo cd sudo";
constexpr std::string_view kSqlKeywords =
    "select from where insert into values update set delete create table drop alter add "
    "primary key foreign references join left right inner outer full on as and or not null "
    "is in like between group by order having limit offset distinct union all index view "
    "begin commit rollback case when then else end exists default unique check returning with";
constexpr std::string_view kSqlTypes =
    "int integer bigint smallint text varchar char boolean bool date timestamp real float "
    "double numeric decimal serial uuid json jsonb blob";
constexpr std::string_view kLuaKeywords =
    "and break do else elseif end for function goto if in local not or repeat return then "
    "until while";
constexpr std::string_view kJavaKeywords =
    "abstract assert break case catch class const continue default do else enum extends "
    "final finally for goto if implements import instanceof interface native new package "
    "private protected public return static strictfp super switch synchronized this throw "
    "throws transient try volatile while var record sealed permits yield fun val when "
    "object companion data override open internal lateinit init is in out by suspend "
    "func let guard struct protocol extension mutating inout some";
constexpr std::string_view kJavaTypes =
    "boolean byte char short int long float double void String Integer Object List Map Int "
    "Long Boolean Unit Any";
constexpr std::string_view kCsKeywords =
    "abstract as base break case catch checked class const continue default delegate do "
    "else enum event explicit extern finally fixed for foreach goto if implicit in interface "
    "internal is lock namespace new operator out override params private protected public "
    "readonly ref return sealed sizeof stackalloc static struct switch this throw try typeof "
    "unchecked unsafe using virtual volatile while async await var record get set init";
constexpr std::string_view kShaderKeywords =
    "fn let var const struct return if else for while loop break continue switch case "
    "default discard uniform in out inout layout precision highp mediump lowp void "
    "cbuffer register static";
constexpr std::string_view kShaderTypes =
    "f32 i32 u32 bool vec2 vec3 vec4 vec2f vec3f vec4f vec2i vec4u mat2 mat3 mat4 mat4x4f "
    "float float2 float3 float4 float4x4 int sampler2D texture_2d sampler array ptr";
constexpr std::string_view kPhpKeywords =
    "abstract and array as break case catch class clone const continue declare default do "
    "echo else elseif empty extends final finally fn for foreach function global if "
    "implements include instanceof interface isset list match namespace new or print "
    "private protected public require return static switch throw trait try unset use var "
    "while yield";
constexpr std::string_view kRubyKeywords =
    "alias and begin break case class def defined do else elsif end ensure false for if in "
    "module next nil not or redo rescue retry return self super then true undef unless "
    "until when while yield require attr_accessor";
constexpr std::string_view kCommonConstants = "true false null nullptr NULL nil None True False undefined NaN Infinity";

bool has_word(std::string_view list, std::string_view w) {
    size_t i = 0;
    while (i < list.size()) {
        size_t e = list.find(' ', i);
        if (e == std::string_view::npos) e = list.size();
        if (list.substr(i, e - i) == w) return true;
        i = e + 1;
    }
    return false;
}

bool ident_start(char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_' || static_cast<unsigned char>(c) >= 0x80; }
bool ident_char(char c) { return ident_start(c) || (c >= '0' && c <= '9'); }
bool digit(char c) { return c >= '0' && c <= '9'; }

std::string lower_id(std::string_view s) {
    std::string out(s);
    for (char& c : out) c = char(std::tolower(static_cast<unsigned char>(c)));
    return out;
}

const Lang* lang_for(std::string_view id) {
    static const Lang c{kCKeywords, kCTypes, kCommonConstants, "//", "", "/*", "*/", true, false, false, true, false};
    static const Lang cpp{kCppKeywords, kCTypes, kCommonConstants, "//", "", "/*", "*/", true, false, false, true, true};
    static const Lang js{kJsKeywords, kJsTypes, kCommonConstants, "//", "", "/*", "*/", true, true, false, false, true};
    static const Lang rust{kRustKeywords, kRustTypes, kCommonConstants, "//", "", "/*", "*/", false, false, false, false, true};
    static const Lang go{kGoKeywords, kGoTypes, kCommonConstants, "//", "", "/*", "*/", true, true, false, false, true};
    static const Lang py{kPyKeywords, kPyTypes, kCommonConstants, "#", "", "", "", true, false, true, false, true};
    static const Lang sh{kShKeywords, "", kCommonConstants, "#", "", "", "", true, true, false, false, false, true};
    static const Lang sql{kSqlKeywords, kSqlTypes, kCommonConstants, "--", "#", "/*", "*/", true, false, false, false, false};
    static const Lang lua{kLuaKeywords, "", kCommonConstants, "--", "", "--[[", "]]", true, false, false, false, true};
    static const Lang java{kJavaKeywords, kJavaTypes, kCommonConstants, "//", "", "/*", "*/", true, false, true, false, true};
    static const Lang cs{kCsKeywords, kCTypes, kCommonConstants, "//", "", "/*", "*/", true, false, false, true, true};
    static const Lang shader{kShaderKeywords, kShaderTypes, kCommonConstants, "//", "", "/*", "*/", false, false, false, true, true};
    static const Lang php{kPhpKeywords, "", kCommonConstants, "//", "#", "/*", "*/", true, false, false, false, true, true};
    static const Lang ruby{kRubyKeywords, "", kCommonConstants, "#", "", "=begin", "=end", true, false, false, false, true};
    const std::string l = lower_id(id);
    if (l == "c" || l == "h") return &c;
    if (l == "cpp" || l == "c++" || l == "cc" || l == "cxx" || l == "hpp" || l == "hh" || l == "objc" || l == "arduino") return &cpp;
    if (l == "js" || l == "javascript" || l == "jsx" || l == "mjs" || l == "cjs" || l == "ts" ||
        l == "typescript" || l == "tsx" || l == "dart") return &js;
    if (l == "rust" || l == "rs") return &rust;
    if (l == "go" || l == "golang") return &go;
    if (l == "python" || l == "py" || l == "python3" || l == "gdscript") return &py;
    if (l == "bash" || l == "sh" || l == "shell" || l == "zsh" || l == "console" || l == "fish" ||
        l == "powershell" || l == "ps1" || l == "dockerfile" || l == "makefile" || l == "cmake") return &sh;
    if (l == "sql" || l == "sqlite" || l == "postgres" || l == "postgresql" || l == "mysql") return &sql;
    if (l == "lua" || l == "luau") return &lua;
    if (l == "java" || l == "kotlin" || l == "kt" || l == "swift" || l == "scala" || l == "groovy") return &java;
    if (l == "cs" || l == "csharp" || l == "c#") return &cs;
    if (l == "wgsl" || l == "glsl" || l == "hlsl" || l == "metal" || l == "frag" || l == "vert") return &shader;
    if (l == "php") return &php;
    if (l == "ruby" || l == "rb") return &ruby;
    return nullptr;
}

struct Out {
    std::vector<Token>& tokens;
    void add(size_t b, size_t e, TokenKind k) {
        if (e <= b || k == TokenKind::Plain) return;
        if (!tokens.empty() && tokens.back().kind == k && tokens.back().end == b) {
            tokens.back().end = uint32_t(e);
            return;
        }
        tokens.push_back(Token{uint32_t(b), uint32_t(e), k});
    }
};

size_t string_end(std::string_view s, size_t i, char q, bool multiline) {
    size_t j = i + 1;
    while (j < s.size()) {
        if (s[j] == '\\') {
            j += 2;
            continue;
        }
        if (s[j] == q) return j + 1;
        if (s[j] == '\n' && !multiline) return j;
        ++j;
    }
    return s.size();
}

void generic(const Lang& lang, std::string_view s, Out& out) {
    size_t i = 0;
    bool line_start = true;
    std::string_view prev_word;
    while (i < s.size()) {
        const char c = s[i];
        if (c == '\n') {
            line_start = true;
            ++i;
            continue;
        }
        if (c == ' ' || c == '\t') {
            ++i;
            continue;
        }
        const std::string_view rest = s.substr(i);
        if (!lang.block_open.empty() && rest.substr(0, lang.block_open.size()) == lang.block_open) {
            size_t e = s.find(lang.block_close, i + lang.block_open.size());
            e = e == std::string_view::npos ? s.size() : e + lang.block_close.size();
            out.add(i, e, TokenKind::Comment);
            i = e;
            continue;
        }
        if ((!lang.line_comment.empty() && rest.substr(0, lang.line_comment.size()) == lang.line_comment) ||
            (!lang.line_comment2.empty() && rest.substr(0, lang.line_comment2.size()) == lang.line_comment2)) {
            if (!(lang.line_comment == "#" && rest.size() > 1 && rest[1] == '!' && i != 0) &&
                !(lang.dollar_vars && i > 0 && s[i - 1] == '$')) {
                size_t e = s.find('\n', i);
                if (e == std::string_view::npos) e = s.size();
                out.add(i, e, TokenKind::Comment);
                i = e;
                continue;
            }
        }
        if (lang.preprocessor && line_start && c == '#') {
            size_t e = i + 1;
            while (e < s.size() && (ident_char(s[e]) || s[e] == ' ')) {
                if (s[e] == ' ' && e > i + 1) break;
                ++e;
            }
            out.add(i, e, TokenKind::Keyword);
            i = e;
            line_start = false;
            continue;
        }
        line_start = false;
        if (lang.triple_quotes && (rest.substr(0, 3) == "\"\"\"" || rest.substr(0, 3) == "'''")) {
            size_t e = s.find(rest.substr(0, 3), i + 3);
            e = e == std::string_view::npos ? s.size() : e + 3;
            out.add(i, e, TokenKind::String);
            i = e;
            continue;
        }
        if (c == '"' || (c == '\'' && lang.single_quote_strings) || (c == '`' && lang.backtick_strings)) {
            const size_t e = string_end(s, i, c, c == '`');
            out.add(i, e, TokenKind::String);
            i = e;
            continue;
        }
        if (c == '\'' && !lang.single_quote_strings) {
            // Rust/shader: a char literal 'x' or '\n'; a lifetime otherwise.
            if (i + 2 < s.size() && (s[i + 2] == '\'' || (s[i + 1] == '\\' && i + 3 < s.size() && s[i + 3] == '\''))) {
                const size_t e = s[i + 1] == '\\' ? i + 4 : i + 3;
                out.add(i, e, TokenKind::String);
                i = e;
                continue;
            }
            size_t e = i + 1;
            while (e < s.size() && ident_char(s[e])) ++e;
            out.add(i, e, TokenKind::Attribute);
            i = e;
            continue;
        }
        if (lang.dollar_vars && c == '$') {
            size_t e = i + 1;
            if (e < s.size() && s[e] == '{') {
                const size_t close = s.find('}', e);
                e = close == std::string_view::npos ? s.size() : close + 1;
            } else {
                while (e < s.size() && (ident_char(s[e]) || s[e] == '@' || s[e] == '#' || s[e] == '?')) ++e;
            }
            out.add(i, e, TokenKind::Property);
            i = e;
            continue;
        }
        if (digit(c) || (c == '.' && i + 1 < s.size() && digit(s[i + 1]))) {
            size_t e = i;
            while (e < s.size() && (ident_char(s[e]) || s[e] == '.' ||
                                    ((s[e] == '+' || s[e] == '-') && (s[e - 1] == 'e' || s[e - 1] == 'E') && !(s[i] == '0' && i + 1 < s.size() && (s[i + 1] == 'x' || s[i + 1] == 'X'))))) {
                if (s[e] == '.' && e + 1 < s.size() && s[e + 1] == '.') break;
                ++e;
            }
            out.add(i, e, TokenKind::Number);
            i = e;
            continue;
        }
        if (ident_start(c) || c == '@') {
            size_t e = i + 1;
            while (e < s.size() && ident_char(s[e])) ++e;
            const std::string_view w = s.substr(i, e - i);
            size_t n = e;
            while (n < s.size() && (s[n] == ' ')) ++n;
            TokenKind k = TokenKind::Plain;
            if (c == '@') {
                k = TokenKind::Attribute;
            } else if (has_word(lang.keywords, w) || (lang.keywords == kSqlKeywords && has_word(lang.keywords, lower_id(w)))) {
                k = TokenKind::Keyword;
            } else if (has_word(lang.constants, w)) {
                k = TokenKind::Constant;
            } else if (has_word(lang.types, w) || (lang.keywords == kSqlKeywords && has_word(lang.types, lower_id(w)))) {
                k = TokenKind::Type;
            } else if (n < s.size() && (s[n] == '(' || (s[n] == '!' && lang.keywords == kRustKeywords))) {
                k = TokenKind::Function;
                if (s[n] == '!') e = n + 1;
            } else if (prev_word == "fn" || prev_word == "def" || prev_word == "func" || prev_word == "function") {
                k = TokenKind::Function;
            } else if (lang.caps_are_types && w[0] >= 'A' && w[0] <= 'Z' && w.size() > 1) {
                bool all_caps = true;
                for (char ch : w) all_caps = all_caps && !(ch >= 'a' && ch <= 'z');
                k = all_caps ? TokenKind::Constant : TokenKind::Type;
            } else if (i > 0 && s[i - 1] == '.') {
                k = TokenKind::Property;
            }
            out.add(i, e, k);
            prev_word = w;
            i = e;
            continue;
        }
        if (std::string_view("+-*/%=<>!&|^~?:").find(c) != std::string_view::npos) {
            out.add(i, i + 1, TokenKind::Operator);
        } else if (std::string_view("()[]{},;.").find(c) != std::string_view::npos) {
            out.add(i, i + 1, TokenKind::Punctuation);
        }
        ++i;
    }
}

void json(std::string_view s, Out& out) {
    size_t i = 0;
    while (i < s.size()) {
        const char c = s[i];
        if (c == '"') {
            const size_t e = string_end(s, i, '"', false);
            size_t n = e;
            while (n < s.size() && (s[n] == ' ' || s[n] == '\t')) ++n;
            out.add(i, e, n < s.size() && s[n] == ':' ? TokenKind::Property : TokenKind::String);
            i = e;
            continue;
        }
        if (c == '/' && i + 1 < s.size() && s[i + 1] == '/') {
            size_t e = s.find('\n', i);
            if (e == std::string_view::npos) e = s.size();
            out.add(i, e, TokenKind::Comment);
            i = e;
            continue;
        }
        if (digit(c) || c == '-') {
            size_t e = i + 1;
            while (e < s.size() && (digit(s[e]) || s[e] == '.' || s[e] == 'e' || s[e] == 'E' || s[e] == '+' || s[e] == '-')) ++e;
            out.add(i, e, TokenKind::Number);
            i = e;
            continue;
        }
        if (ident_start(c)) {
            size_t e = i + 1;
            while (e < s.size() && ident_char(s[e])) ++e;
            out.add(i, e, TokenKind::Constant);
            i = e;
            continue;
        }
        if (std::string_view("{}[],:").find(c) != std::string_view::npos) out.add(i, i + 1, TokenKind::Punctuation);
        ++i;
    }
}

void yaml(std::string_view s, Out& out, bool toml) {
    size_t i = 0;
    while (i < s.size()) {
        size_t e = s.find('\n', i);
        if (e == std::string_view::npos) e = s.size();
        const std::string_view line = s.substr(i, e - i);
        size_t k = 0;
        while (k < line.size() && (line[k] == ' ' || line[k] == '\t' || line[k] == '-')) ++k;
        if (k < line.size() && line[k] == '#') {
            out.add(i + k, e, TokenKind::Comment);
        } else if (toml && k < line.size() && line[k] == '[') {
            out.add(i + k, e, TokenKind::Type);
        } else {
            const size_t sep = line.find(toml ? '=' : ':', k);
            size_t vb = k;
            if (sep != std::string_view::npos && line.find('"', k) > sep) {
                out.add(i + k, i + sep, TokenKind::Property);
                vb = sep + 1;
            }
            while (vb < line.size() && line[vb] == ' ') ++vb;
            if (vb < line.size()) {
                const std::string_view v = line.substr(vb);
                const size_t hash = v.find(" #");
                const std::string_view val = hash == std::string_view::npos ? v : v.substr(0, hash);
                TokenKind kind = TokenKind::String;
                if (val == "true" || val == "false" || val == "null" || val == "~" || val == "yes" || val == "no") kind = TokenKind::Constant;
                else if (!val.empty() && (digit(val[0]) || (val[0] == '-' && val.size() > 1 && digit(val[1])))) kind = TokenKind::Number;
                else if (sep == std::string_view::npos && k == 0) kind = TokenKind::Plain;
                out.add(i + vb, i + vb + val.size(), kind);
                if (hash != std::string_view::npos) out.add(i + vb + hash + 1, e, TokenKind::Comment);
            }
        }
        i = e + 1;
    }
}

void markup(std::string_view s, Out& out) {
    size_t i = 0;
    while (i < s.size()) {
        if (s.substr(i, 4) == "<!--") {
            size_t e = s.find("-->", i);
            e = e == std::string_view::npos ? s.size() : e + 3;
            out.add(i, e, TokenKind::Comment);
            i = e;
            continue;
        }
        if (s[i] == '<') {
            size_t e = i + 1;
            if (e < s.size() && (s[e] == '/' || s[e] == '!' || s[e] == '?')) ++e;
            out.add(i, e, TokenKind::Punctuation);
            const size_t nb = e;
            while (e < s.size() && (ident_char(s[e]) || s[e] == '-' || s[e] == ':')) ++e;
            out.add(nb, e, TokenKind::Tag);
            while (e < s.size() && s[e] != '>') {
                if (s[e] == '"' || s[e] == '\'') {
                    const size_t se = string_end(s, e, s[e], true);
                    out.add(e, se, TokenKind::String);
                    e = se;
                    continue;
                }
                if (ident_start(s[e])) {
                    const size_t ab = e;
                    while (e < s.size() && (ident_char(s[e]) || s[e] == '-' || s[e] == ':')) ++e;
                    out.add(ab, e, TokenKind::Attribute);
                    continue;
                }
                ++e;
            }
            if (e < s.size()) {
                out.add(s[e - 1] == '/' ? e - 1 : e, e + 1, TokenKind::Punctuation);
                ++e;
            }
            i = e;
            continue;
        }
        if (s[i] == '&') {
            const size_t semi = s.find(';', i);
            if (semi != std::string_view::npos && semi - i < 10) {
                out.add(i, semi + 1, TokenKind::Constant);
                i = semi + 1;
                continue;
            }
        }
        ++i;
    }
}

void css(std::string_view s, Out& out) {
    size_t i = 0;
    int depth = 0;
    while (i < s.size()) {
        const char c = s[i];
        if (s.substr(i, 2) == "/*") {
            size_t e = s.find("*/", i + 2);
            e = e == std::string_view::npos ? s.size() : e + 2;
            out.add(i, e, TokenKind::Comment);
            i = e;
            continue;
        }
        if (c == '{') { ++depth; out.add(i, i + 1, TokenKind::Punctuation); ++i; continue; }
        if (c == '}') { depth = std::max(0, depth - 1); out.add(i, i + 1, TokenKind::Punctuation); ++i; continue; }
        if (c == '"' || c == '\'') {
            const size_t e = string_end(s, i, c, false);
            out.add(i, e, TokenKind::String);
            i = e;
            continue;
        }
        if (c == '@') {
            size_t e = i + 1;
            while (e < s.size() && (ident_char(s[e]) || s[e] == '-')) ++e;
            out.add(i, e, TokenKind::Keyword);
            i = e;
            continue;
        }
        if (depth == 0) {
            if (c == '.' || c == '#' || c == ':' || ident_start(c)) {
                size_t e = i + 1;
                while (e < s.size() && (ident_char(s[e]) || s[e] == '-')) ++e;
                out.add(i, e, c == '.' || c == '#' ? TokenKind::Type : c == ':' ? TokenKind::Keyword : TokenKind::Tag);
                i = e;
                continue;
            }
        } else {
            if (ident_start(c) || c == '-') {
                size_t e = i + 1;
                while (e < s.size() && (ident_char(s[e]) || s[e] == '-')) ++e;
                size_t n = e;
                while (n < s.size() && s[n] == ' ') ++n;
                out.add(i, e, n < s.size() && s[n] == ':' ? TokenKind::Property : (n < s.size() && s[n] == '(' ? TokenKind::Function : TokenKind::Constant));
                i = e;
                continue;
            }
            if (digit(c) || c == '#') {
                size_t e = i + 1;
                while (e < s.size() && (ident_char(s[e]) || s[e] == '.' || s[e] == '%')) ++e;
                out.add(i, e, TokenKind::Number);
                i = e;
                continue;
            }
        }
        ++i;
    }
}

void diff(std::string_view s, Out& out) {
    size_t i = 0;
    while (i < s.size()) {
        size_t e = s.find('\n', i);
        if (e == std::string_view::npos) e = s.size();
        const char c = s[i];
        if (s.substr(i, 2) == "@@") out.add(i, e, TokenKind::Function);
        else if (s.substr(i, 3) == "+++" || s.substr(i, 3) == "---" || s.substr(i, 4) == "diff") out.add(i, e, TokenKind::Heading);
        else if (c == '+') out.add(i, e, TokenKind::Inserted);
        else if (c == '-') out.add(i, e, TokenKind::Deleted);
        i = e + 1;
    }
}

void md(std::string_view s, Out& out) {
    size_t i = 0;
    bool fence = false;
    while (i < s.size()) {
        size_t e = s.find('\n', i);
        if (e == std::string_view::npos) e = s.size();
        const std::string_view line = s.substr(i, e - i);
        if (line.substr(0, 3) == "```" || line.substr(0, 3) == "~~~") {
            fence = !fence;
            out.add(i, e, TokenKind::Comment);
        } else if (fence) {
            out.add(i, e, TokenKind::String);
        } else if (!line.empty() && line[0] == '#') {
            out.add(i, e, TokenKind::Heading);
        } else if (!line.empty() && line[0] == '>') {
            out.add(i, e, TokenKind::Comment);
        } else {
            size_t k = 0;
            while (k < line.size() && line[k] == ' ') ++k;
            if (k + 1 < line.size() && (line[k] == '-' || line[k] == '*' || line[k] == '+') && line[k + 1] == ' ') {
                out.add(i + k, i + k + 1, TokenKind::Keyword);
            }
            for (size_t j = k; j < line.size(); ++j) {
                if (line[j] == '`') {
                    const size_t c = line.find('`', j + 1);
                    if (c == std::string_view::npos) break;
                    out.add(i + j, i + c + 1, TokenKind::String);
                    j = c;
                } else if (line[j] == '[') {
                    const size_t c = line.find("](", j);
                    if (c == std::string_view::npos) continue;
                    const size_t p = line.find(')', c);
                    if (p == std::string_view::npos) continue;
                    out.add(i + j, i + c + 1, TokenKind::Function);
                    out.add(i + c + 1, i + p + 1, TokenKind::Property);
                    j = p;
                } else if (line.substr(j, 2) == "**") {
                    const size_t c = line.find("**", j + 2);
                    if (c == std::string_view::npos) continue;
                    out.add(i + j, i + c + 2, TokenKind::Keyword);
                    j = c + 1;
                }
            }
        }
        i = e + 1;
    }
}

} // namespace

std::vector<Token> highlight(std::string_view language, std::string_view code) {
    std::vector<Token> tokens;
    Out out{tokens};
    const std::string l = lower_id(language);
    if (l == "json" || l == "jsonc" || l == "json5" || l == "geojson") json(code, out);
    else if (l == "yaml" || l == "yml") yaml(code, out, false);
    else if (l == "toml" || l == "ini" || l == "cfg" || l == "conf" || l == "properties" || l == "env") yaml(code, out, true);
    else if (l == "html" || l == "xml" || l == "svg" || l == "vue" || l == "svelte" || l == "xhtml" || l == "plist") markup(code, out);
    else if (l == "css" || l == "scss" || l == "less" || l == "sass") css(code, out);
    else if (l == "diff" || l == "patch") diff(code, out);
    else if (l == "md" || l == "markdown") md(code, out);
    else if (const Lang* lang = lang_for(l)) generic(*lang, code, out);
    return tokens;
}

} // namespace bamboo::markdown