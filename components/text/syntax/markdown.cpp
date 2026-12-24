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

#include <bamboo/components/text/TextMarkdown.hpp>

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <map>
#include <string>
#include <string_view>
#include <vector>

namespace bamboo::txt::markdown {

namespace {

using Runs = std::vector<TextRun>;

struct Context {
    std::map<std::string, std::string, std::less<>> references;
};

bool is_space(char c) { return c == ' ' || c == '\t' || c == '\r' || c == '\n'; }

bool is_ascii_alnum(char c) {
    const unsigned char u = static_cast<unsigned char>(c);
    return std::isalnum(u) != 0;
}

bool is_ascii_punct(char c) {
    const unsigned char u = static_cast<unsigned char>(c);
    return std::ispunct(u) != 0;
}

std::string_view trim(std::string_view value) {
    while (!value.empty() && is_space(value.front())) value.remove_prefix(1);
    while (!value.empty() && is_space(value.back())) value.remove_suffix(1);
    return value;
}

bool same_style(const TextRun& a, const TextRun& b) {
    return a.weight == b.weight && a.weight_num == b.weight_num && a.italic == b.italic &&
           a.underline == b.underline && a.strikethrough == b.strikethrough &&
           a.code == b.code && a.link == b.link && a.image == b.image &&
           a.color.r == b.color.r && a.color.g == b.color.g && a.color.b == b.color.b &&
           a.color.a == b.color.a && a.href == b.href;
}

void append_run(Runs& out, std::string_view text, const TextRun& style) {
    if (text.empty()) return;
    if (!out.empty() && same_style(out.back(), style)) {
        out.back().text.append(text);
        return;
    }
    TextRun run = style;
    run.text.assign(text);
    out.push_back(std::move(run));
}

size_t count_char(std::string_view text, size_t at, char c) {
    size_t count = 0;
    while (at + count < text.size() && text[at + count] == c) ++count;
    return count;
}

void append_utf8(std::string& out, uint32_t codepoint) {
    if (codepoint <= 0x7F) {
        out.push_back(char(codepoint));
    } else if (codepoint <= 0x7FF) {
        out.push_back(char(0xC0 | (codepoint >> 6)));
        out.push_back(char(0x80 | (codepoint & 0x3F)));
    } else if (codepoint <= 0xFFFF) {
        out.push_back(char(0xE0 | (codepoint >> 12)));
        out.push_back(char(0x80 | ((codepoint >> 6) & 0x3F)));
        out.push_back(char(0x80 | (codepoint & 0x3F)));
    } else if (codepoint <= 0x10FFFF) {
        out.push_back(char(0xF0 | (codepoint >> 18)));
        out.push_back(char(0x80 | ((codepoint >> 12) & 0x3F)));
        out.push_back(char(0x80 | ((codepoint >> 6) & 0x3F)));
        out.push_back(char(0x80 | (codepoint & 0x3F)));
    }
}

bool decode_entity(std::string_view text, size_t at, std::string& out, size_t& next) {
    const size_t semi = text.find(';', at + 1);
    if (semi == std::string_view::npos || semi - at > 12) return false;
    const std::string_view name = text.substr(at + 1, semi - at - 1);

    if (name == "amp") { out.push_back('&'); }
    else if (name == "lt") { out.push_back('<'); }
    else if (name == "gt") { out.push_back('>'); }
    else if (name == "quot") { out.push_back('"'); }
    else if (name == "apos") { out.push_back('\''); }
    else if (name == "nbsp") { out.append("\xC2\xA0"); }
    else if (!name.empty() && name.front() == '#') {
        uint32_t codepoint = 0;
        bool hex = name.size() > 1 && (name[1] == 'x' || name[1] == 'X');
        const size_t start = hex ? 2 : 1;
        if (start >= name.size()) return false;
        for (size_t i = start; i < name.size(); ++i) {
            const char c = name[i];
            uint32_t digit = 0;
            if (c >= '0' && c <= '9') digit = uint32_t(c - '0');
            else if (hex && c >= 'a' && c <= 'f') digit = uint32_t(c - 'a' + 10);
            else if (hex && c >= 'A' && c <= 'F') digit = uint32_t(c - 'A' + 10);
            else return false;
            codepoint = codepoint * (hex ? 16u : 10u) + digit;
            if (codepoint > 0x10FFFF) return false;
        }
        append_utf8(out, codepoint);
    } else {
        return false;
    }

    next = semi + 1;
    return true;
}

size_t find_code_close(std::string_view text, size_t from, size_t ticks) {
    for (size_t j = from; j < text.size();) {
        if (text[j] != '`') {
            ++j;
            continue;
        }
        const size_t run = count_char(text, j, '`');
        if (run == ticks) return j;
        j += run;
    }
    return std::string_view::npos;
}

size_t find_bracket_close(std::string_view text, size_t open) {
    int depth = 0;
    for (size_t j = open; j < text.size(); ++j) {
        const char c = text[j];
        if (c == '\\') {
            ++j;
            continue;
        }
        if (c == '[') {
            ++depth;
        } else if (c == ']') {
            --depth;
            if (depth == 0) return j;
        }
    }
    return std::string_view::npos;
}

bool parse_destination(std::string_view text, size_t open_paren, std::string& href,
                       size_t& next) {
    size_t j = open_paren + 1;
    while (j < text.size() && is_space(text[j])) ++j;
    if (j >= text.size()) return false;

    if (text[j] == '<') {
        const size_t close = text.find('>', j + 1);
        if (close == std::string_view::npos) return false;
        href.assign(text.substr(j + 1, close - j - 1));
        j = close + 1;
    } else {
        const size_t start = j;
        int depth = 0;
        while (j < text.size()) {
            const char c = text[j];
            if (c == '\\' && j + 1 < text.size()) {
                j += 2;
                continue;
            }
            if (c == '(') {
                ++depth;
                ++j;
                continue;
            }
            if (c == ')') {
                if (depth == 0) break;
                --depth;
                ++j;
                continue;
            }
            if (is_space(c)) break;
            ++j;
        }
        href.assign(text.substr(start, j - start));
    }

    while (j < text.size() && is_space(text[j])) ++j;
    if (j < text.size() && (text[j] == '"' || text[j] == '\'' || text[j] == '(')) {
        const char close_char = text[j] == '"' ? '"' : (text[j] == '\'' ? '\'' : ')');
        ++j;
        while (j < text.size() && text[j] != close_char) {
            if (text[j] == '\\' && j + 1 < text.size()) ++j;
            ++j;
        }
        if (j < text.size()) ++j;
        while (j < text.size() && is_space(text[j])) ++j;
    }

    if (j >= text.size() || text[j] != ')') return false;
    next = j + 1;
    return !href.empty();
}

size_t find_delimiter_close(std::string_view text, size_t from, char delimiter, size_t count) {
    for (size_t j = from; j < text.size();) {
        const char c = text[j];
        if (c == '\\') {
            j += 2;
            continue;
        }
        if (c == '`') {
            const size_t ticks = count_char(text, j, '`');
            const size_t close = find_code_close(text, j + ticks, ticks);
            if (close != std::string_view::npos) {
                j = close + ticks;
                continue;
            }
        }
        if (c != delimiter) {
            ++j;
            continue;
        }

        const size_t run = count_char(text, j, delimiter);
        if (run >= count) {
            // Use the last `count` delimiters of a longer run. That is what
            // lets **strong *emphasis*** close both spans correctly.
            const size_t candidate = j + (run - count);
            // A single * must not close on the ** of a nested strong span.
            if (!(count == 1 && run > 1)) {
                const bool after_ok =
                    delimiter != '_' || candidate + count >= text.size() ||
                    !is_ascii_alnum(text[candidate + count]);
                if (candidate > from && after_ok) return candidate;
            }
        }
        j += run;
    }
    return std::string_view::npos;
}

void parse_inline(std::string_view text, const TextRun& style, Context& context, Runs& out);

void emit_link(std::string_view label, const TextRun& style, const std::string& href, bool image,
               Context& context, Runs& out) {
    TextRun link = style;
    link.link = !image;
    link.underline = !image;
    link.image = image;
    link.italic = image || style.italic;
    link.href = href;

    if (label.empty()) label = href;
    parse_inline(label, link, context, out);
}

size_t bare_url_end(std::string_view text, size_t at) {
    size_t end = at;
    while (end < text.size() && !is_space(text[end]) && text[end] != '<' &&
           text[end] != '>') {
        ++end;
    }
    while (end > at) {
        const char c = text[end - 1];
        if (c == '.' || c == ',' || c == ';' || c == ':' || c == '!' || c == '?') {
            --end;
            continue;
        }
        if (c == ')' ) {
            size_t opens = 0, closes = 0;
            for (size_t i = at; i < end; ++i) {
                if (text[i] == '(') ++opens;
                else if (text[i] == ')') ++closes;
            }
            if (closes > opens) {
                --end;
                continue;
            }
        }
        break;
    }
    return end;
}

void parse_inline(std::string_view text, const TextRun& style, Context& context, Runs& out) {
    std::string buffer;

    auto flush = [&] {
        if (buffer.empty()) return;
        append_run(out, buffer, style);
        buffer.clear();
    };

    size_t i = 0;
    while (i < text.size()) {
        const char c = text[i];

        // Escapes: \* renders a literal star; backslash + newline is a break.
        if (c == '\\') {
            if (i + 1 < text.size()) {
                const char next = text[i + 1];
                if (next == '\n') {
                    while (!buffer.empty() && buffer.back() == ' ') buffer.pop_back();
                    flush();
                    append_run(out, "\n", style);
                    i += 2;
                    continue;
                }
                if (is_ascii_punct(next)) {
                    buffer.push_back(next);
                    i += 2;
                    continue;
                }
            }
            buffer.push_back('\\');
            ++i;
            continue;
        }

        // Code spans win over every other inline construct.
        if (c == '`') {
            const size_t ticks = count_char(text, i, '`');
            const size_t close = find_code_close(text, i + ticks, ticks);
            if (close != std::string_view::npos) {
                std::string code(text.substr(i + ticks, close - i - ticks));
                for (char& ch : code) {
                    if (ch == '\n' || ch == '\r') ch = ' ';
                }
                if (code.size() >= 2 && code.front() == ' ' && code.back() == ' ' &&
                    code.find_first_not_of(' ') != std::string::npos) {
                    code = code.substr(1, code.size() - 2);
                }
                TextRun code_style = style;
                code_style.code = true;
                flush();
                append_run(out, code, code_style);
                i = close + ticks;
                continue;
            }
        }

        // Images and links.
        const bool image = c == '!' && i + 1 < text.size() && text[i + 1] == '[';
        if (c == '[' || image) {
            const size_t open = image ? i + 1 : i;
            const size_t close = find_bracket_close(text, open);
            if (close != std::string_view::npos) {
                const std::string_view label = text.substr(open + 1, close - open - 1);
                const std::string_view label_raw = trim(label);
                bool emitted = false;

                if (close + 1 < text.size() && text[close + 1] == '(') {
                    std::string href;
                    size_t next = 0;
                    if (parse_destination(text, close + 1, href, next)) {
                        flush();
                        emit_link(label, style, href, image, context, out);
                        i = next;
                        emitted = true;
                    }
                } else if (close + 1 < text.size() && text[close + 1] == '[') {
                    const size_t ref_close = find_bracket_close(text, close + 1);
                    if (ref_close != std::string_view::npos) {
                        std::string_view id = trim(text.substr(close + 2, ref_close - close - 2));
                        if (id.empty()) id = label_raw;
                        const auto it = context.references.find(std::string(id));
                        if (it != context.references.end()) {
                            flush();
                            emit_link(label, style, it->second, image, context, out);
                            i = ref_close + 1;
                            emitted = true;
                        }
                    }
                } else if (!label_raw.empty()) {
                    const auto it = context.references.find(std::string(label_raw));
                    if (it != context.references.end()) {
                        flush();
                        emit_link(label, style, it->second, image, context, out);
                        i = close + 1;
                        emitted = true;
                    }
                }

                if (emitted) continue;
            }
        }

        // Autolinks, emails and <br>.
        if (c == '<') {
            const size_t close = text.find('>', i + 1);
            if (close != std::string_view::npos) {
                const std::string_view inner = text.substr(i + 1, close - i - 1);
                if (inner == "br" || inner == "br/" || inner == "br /") {
                    while (!buffer.empty() && buffer.back() == ' ') buffer.pop_back();
                    flush();
                    append_run(out, "\n", style);
                    i = close + 1;
                    continue;
                }
                const bool http = inner.starts_with("http://") || inner.starts_with("https://");
                const bool mailto = inner.starts_with("mailto:");
                const bool email = !http && !mailto && inner.find('@') != std::string_view::npos &&
                                   inner.find(' ') == std::string_view::npos;
                if (http || mailto || email) {
                    TextRun link = style;
                    link.link = true;
                    link.underline = true;
                    link.href = email ? "mailto:" + std::string(inner) : std::string(inner);
                    flush();
                    append_run(out, inner, link);
                    i = close + 1;
                    continue;
                }
                flush();
                append_run(out, text.substr(i, close - i + 1), style);
                i = close + 1;
                continue;
            }
        }

        // GFM autolinks: bare http(s) and www URLs.
        if ((c == 'h' || c == 'w') && (i == 0 || !is_ascii_alnum(text[i - 1]))) {
            const bool http = text.substr(i).starts_with("http://") ||
                              text.substr(i).starts_with("https://");
            const bool www = text.substr(i).starts_with("www.");
            if (http || www) {
                const size_t end = bare_url_end(text, i);
                if (end > i) {
                    const std::string_view url = text.substr(i, end - i);
                    TextRun link = style;
                    link.link = true;
                    link.underline = true;
                    link.href = www ? "https://" + std::string(url) : std::string(url);
                    flush();
                    append_run(out, url, link);
                    i = end;
                    continue;
                }
            }
        }

        // Strikethrough (GFM).
        if (c == '~' && i + 1 < text.size() && text[i + 1] == '~') {
            const size_t close = find_delimiter_close(text, i + 2, '~', 2);
            if (close != std::string_view::npos && close > i + 2) {
                TextRun strike = style;
                strike.strikethrough = true;
                flush();
                parse_inline(text.substr(i + 2, close - i - 2), strike, context, out);
                i = close + 2;
                continue;
            }
        }

        // Emphasis / strong. Try the longest delimiter run first.
        if (c == '*' || c == '_') {
            const size_t run = count_char(text, i, c);
            const bool intraword_underscore = c == '_' && i > 0 && is_ascii_alnum(text[i - 1]);
            if (run <= 3 && !intraword_underscore && i + run < text.size() &&
                !is_space(text[i + run])) {
                bool handled = false;
                for (size_t take = run; take >= 1; --take) {
                    const size_t close = find_delimiter_close(text, i + take, c, take);
                    if (close == std::string_view::npos) continue;

                    TextRun inner_style = style;
                    if (take >= 2) {
                        inner_style.weight = FontWeight::Bold;
                        inner_style.weight_num = 0.0f;
                    }
                    if (take == 1 || take == 3) inner_style.italic = true;

                    flush();
                    parse_inline(text.substr(i + take, close - i - take), inner_style, context,
                                 out);
                    i = close + take;
                    handled = true;
                    break;
                }
                if (handled) continue;
                buffer.append(text.substr(i, run));
                i += run;
                continue;
            }
        }

        // Entities.
        if (c == '&') {
            std::string decoded;
            size_t next = 0;
            if (decode_entity(text, i, decoded, next)) {
                buffer.append(decoded);
                i = next;
                continue;
            }
        }

        if (c == '\n') {
            while (!buffer.empty() && buffer.back() == ' ') buffer.pop_back();
            flush();
            append_run(out, "\n", style);
            ++i;
            continue;
        }

        buffer.push_back(c);
        ++i;
    }

    flush();
}

std::string collect_references(std::string_view source, Context& context) {
    std::string cleaned;
    cleaned.reserve(source.size());

    size_t pos = 0;
    while (pos <= source.size()) {
        const size_t end = source.find('\n', pos);
        const size_t line_end = end == std::string_view::npos ? source.size() : end;
        const std::string_view line = source.substr(pos, line_end - pos);

        bool definition = false;
        size_t k = 0;
        while (k < line.size() && k < 3 && line[k] == ' ') ++k;
        if (k < line.size() && line[k] == '[') {
            const size_t close = line.find(']', k + 1);
            if (close != std::string_view::npos && close + 1 < line.size() &&
                line[close + 1] == ':') {
                const std::string_view id = trim(line.substr(k + 1, close - k - 1));
                std::string_view rest = trim(line.substr(close + 2));
                std::string_view dest = rest;
                if (!dest.empty() && dest.front() == '<') {
                    const size_t gt = dest.find('>');
                    if (gt != std::string_view::npos) dest = dest.substr(1, gt - 1);
                } else {
                    const size_t space = dest.find_first_of(" \t");
                    if (space != std::string_view::npos) dest = dest.substr(0, space);
                }
                if (!id.empty() && !dest.empty()) {
                    context.references[std::string(id)] = std::string(dest);
                    definition = true;
                }
            }
        }

        if (!definition) {
            cleaned.append(line);
            if (line_end < source.size()) cleaned.push_back('\n');
        }
        if (line_end >= source.size()) break;
        pos = line_end + 1;
    }

    return cleaned;
}

} // namespace

std::vector<TextRun> parse(std::string_view value, FontWeight base_weight,
                           float base_weight_num) {
    Context context;
    const std::string cleaned = collect_references(value, context);

    TextRun base;
    base.weight = base_weight;
    base.weight_num = base_weight_num;

    Runs out;
    parse_inline(cleaned, base, context, out);
    return out;
}

} // namespace bamboo::txt::markdown
