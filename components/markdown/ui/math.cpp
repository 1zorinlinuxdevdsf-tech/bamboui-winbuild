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

// Math rendering: ViewProps::render_math wins (inline and block); otherwise
// simple formulas use tex_to_unicode in the text node, and structured block
// formulas (fractions, square roots, matrices/environments) get a native
// stacked fallback built from flex/grid Elements. Not a full TeX engine.

#include "MarkdownUi.hpp"

#include <algorithm>
#include <string>

namespace bamboo::markdown::ui {

namespace {

Element math_text(const Ctx& ctx, std::string_view unicode, float size) {
    std::string s(unicode);
    Element el = text(s);
    TextRun run;
    run.text = s;
    run.italic = true;
    run.color = ctx.heading;
    el.text_runs(std::vector<TextRun>{std::move(run)});
    el.text_size(size).font_family(ctx.family).text_color(ctx.heading)
        .leading(1.25f).text_selectable(ctx.props.selectable);
    if (!ctx.props.selectable) el.disable_cursor(Cursor::IBeam);
    return el;
}

class Typesetter {
public:
    Typesetter(const Ctx& ctx, std::string_view tex, float size)
        : m_ctx(ctx), m_s(tex), m_size(size) {}

    Element run() { return sequence('\0'); }

private:
    const Ctx& m_ctx;
    std::string_view m_s;
    size_t m_i = 0;
    float m_size = 15.0f;

    void skip_spaces() {
        while (m_i < m_s.size() && (m_s[m_i] == ' ' || m_s[m_i] == '\n' || m_s[m_i] == '\t')) ++m_i;
    }

    Element flush_text(Element& row_el, std::string& buffer) {
        if (buffer.empty()) return {};
        Element el = math_text(m_ctx, tex_to_unicode(buffer), m_size);
        buffer.clear();
        row_el.child(std::move(el));
        return {};
    }

    Element group_arg() {
        skip_spaces();
        if (m_i < m_s.size() && m_s[m_i] == '{') {
            ++m_i;
            return sequence('}');
        }
        if (m_i >= m_s.size()) return math_text(m_ctx, "", m_size);
        // Single atom.
        if (m_s[m_i] == '\\') {
            const size_t start = m_i;
            ++m_i;
            if (m_i < m_s.size() && m_s[m_i] != '\\') {
                while (m_i < m_s.size() && ((m_s[m_i] >= 'a' && m_s[m_i] <= 'z') ||
                                            (m_s[m_i] >= 'A' && m_s[m_i] <= 'Z'))) ++m_i;
            } else if (m_i < m_s.size()) {
                ++m_i;
            }
            return math_text(m_ctx, tex_to_unicode(m_s.substr(start, m_i - start)), m_size);
        }
        const size_t start = m_i;
        // One UTF-8 codepoint.
        const unsigned char c = static_cast<unsigned char>(m_s[m_i]);
        size_t len = 1;
        if (c >= 0xF0) len = 4;
        else if (c >= 0xE0) len = 3;
        else if (c >= 0xC0) len = 2;
        m_i += std::min(len, m_s.size() - m_i);
        return math_text(m_ctx, tex_to_unicode(m_s.substr(start, m_i - start)), m_size);
    }

    Element fraction() {
        Element num = group_arg();
        Element den = group_arg();
        Element stack = col().items_center().gap(1.0f).shrink(0.0f);
        stack.child(std::move(num));
        Element bar = div().w(pct(100.0f)).min_w(px(m_size * 1.4f)).h(px(1.0f))
                          .bg(m_ctx.heading).my(1.0f);
        stack.child(std::move(bar));
        stack.child(std::move(den));
        return stack;
    }

    Element sqrt() {
        skip_spaces();
        std::string index_text;
        if (m_i < m_s.size() && m_s[m_i] == '[') {
            ++m_i;
            const size_t b = m_i;
            while (m_i < m_s.size() && m_s[m_i] != ']') ++m_i;
            index_text = std::string(m_s.substr(b, m_i - b));
            if (m_i < m_s.size()) ++m_i;
        }
        Element arg = group_arg();
        Element wrap = row().items_center().gap(1.0f).shrink(0.0f);
        if (!index_text.empty()) {
            Element idx = math_text(m_ctx, tex_to_unicode(index_text), m_size * 0.62f);
            idx.text_offset(0.0f, -m_size * 0.35f);
            wrap.child(std::move(idx));
        }
        Element rad = math_text(m_ctx, "√", m_size * 1.1f);
        wrap.child(std::move(rad));
        Element content = col().items_start().gap(0.0f).shrink(0.0f);
        content.child(div().w(pct(100.0f)).h(px(1.0f)).bg(m_ctx.heading));
        content.child(std::move(arg));
        wrap.child(std::move(content));
        return wrap;
    }

    Element matrix(std::string_view env) {
        const std::string end_token = "\\end{" + std::string(env) + "}";
        const size_t end_pos = m_s.find(end_token, m_i);
        if (end_pos == std::string_view::npos) return math_text(m_ctx, tex_to_unicode(m_s.substr(m_i)), m_size);
        const std::string_view body = m_s.substr(m_i, end_pos - m_i);
        m_i = end_pos + end_token.size();
        std::vector<std::vector<Element>> rows;
        rows.emplace_back();
        size_t start = 0;
        auto flush_cell = [&](size_t end) {
            std::string_view cell = body.substr(start, end - start);
            Typesetter sub(m_ctx, cell, m_size);
            rows.back().push_back(sub.run());
        };
        for (size_t i = 0; i < body.size(); ++i) {
            if (body[i] == '\\' && i + 1 < body.size() && body[i + 1] == '\\') {
                flush_cell(i);
                start = i + 2;
                rows.emplace_back();
                ++i;
                continue;
            }
            if (body[i] == '&') {
                flush_cell(i);
                start = i + 1;
            }
        }
        flush_cell(body.size());
        Element grid = col().items_center().gap(m_size * 0.3f).shrink(0.0f);
        for (auto& row_cells : rows) {
            Element row_el = row().items_center().gap(m_size * 0.8f).shrink(0.0f);
            for (Element& cell : row_cells) row_el.child(std::move(cell));
            grid.child(std::move(row_el));
        }
        if (env == "pmatrix" || env == "bmatrix" || env == "vmatrix" || env == "matrix") {
            Element out = row().items_center().gap(m_size * 0.2f).shrink(0.0f);
            if (env == "pmatrix" || env == "bmatrix") {
                out.child(math_text(m_ctx, env == "bmatrix" ? "[" : "(", m_size * 1.6f));
            }
            out.child(std::move(grid));
            if (env == "pmatrix" || env == "bmatrix") {
                out.child(math_text(m_ctx, env == "bmatrix" ? "]" : ")", m_size * 1.6f));
            }
            return out;
        }
        return grid;
    }

    Element sequence(char stop) {
        Element row_el = row().items_center().gap(m_size * 0.12f).wrap().shrink(0.0f);
        std::string buffer;
        while (m_i < m_s.size()) {
            if (stop != '\0' && m_s[m_i] == stop) {
                ++m_i;
                break;
            }
            if (m_s[m_i] == '\\') {
                const size_t cmd_start = m_i;
                ++m_i;
                if (m_i < m_s.size() && !((m_s[m_i] >= 'a' && m_s[m_i] <= 'z') ||
                                          (m_s[m_i] >= 'A' && m_s[m_i] <= 'Z'))) {
                    buffer += m_s.substr(cmd_start, ++m_i - cmd_start);
                    continue;
                }
                const size_t name_b = m_i;
                while (m_i < m_s.size() && ((m_s[m_i] >= 'a' && m_s[m_i] <= 'z') ||
                                            (m_s[m_i] >= 'A' && m_s[m_i] <= 'Z'))) ++m_i;
                const std::string_view name = m_s.substr(name_b, m_i - name_b);
                if (name == "frac" || name == "dfrac" || name == "tfrac") {
                    flush_text(row_el, buffer);
                    row_el.child(fraction());
                    continue;
                }
                if (name == "sqrt") {
                    flush_text(row_el, buffer);
                    row_el.child(sqrt());
                    continue;
                }
                if (name == "begin") {
                    skip_spaces();
                    std::string env;
                    if (m_i < m_s.size() && m_s[m_i] == '{') {
                        ++m_i;
                        const size_t b = m_i;
                        while (m_i < m_s.size() && m_s[m_i] != '}') ++m_i;
                        env = std::string(m_s.substr(b, m_i - b));
                        if (m_i < m_s.size()) ++m_i;
                    }
                    if (!env.empty()) {
                        flush_text(row_el, buffer);
                        row_el.child(matrix(env));
                        continue;
                    }
                }
                if (name == "text" || name == "mathrm" || name == "mathbf" || name == "mathit" ||
                    name == "operatorname") {
                    // Keep the argument text in the linear buffer.
                    skip_spaces();
                    if (m_i < m_s.size() && m_s[m_i] == '{') {
                        ++m_i;
                        const size_t b = m_i;
                        while (m_i < m_s.size() && m_s[m_i] != '}') ++m_i;
                        buffer += m_s.substr(b, m_i - b);
                        if (m_i < m_s.size()) ++m_i;
                        continue;
                    }
                }
                buffer += m_s.substr(cmd_start, m_i - cmd_start);
                continue;
            }
            if (m_s[m_i] == '{') {
                // Non-structural group: keep raw for tex_to_unicode.
                buffer.push_back(m_s[m_i++]);
                continue;
            }
            buffer.push_back(m_s[m_i++]);
        }
        flush_text(row_el, buffer);
        return row_el;
    }
};

} // namespace

Element math_block(Ctx& ctx, const Block& b) {
    if (ctx.props.render_math) {
        Element custom = ctx.props.render_math(ctx.ui, MathInfo{b.text, true});
        if (custom.valid()) {
            if (ctx.props.parts.math_block) ctx.props.parts.math_block(custom);
            return custom;
        }
    }
    Element box = col().w(pct(100.0f)).items_center().gap(4.0f).py(ctx.size * 0.35f);
    if (ctx.props.math_typeset && tex_has_structure(b.text)) {
        Typesetter ts(ctx, b.text, ctx.size * 1.12f);
        Element typeset = ts.run();
        typeset.text_selectable(ctx.props.selectable);
        if (!ctx.props.selectable) typeset.disable_cursor(Cursor::IBeam);
        box.child(std::move(typeset));
    } else {
        Element m = text(tex_to_unicode(b.text));
        m.text_size(ctx.size * 1.12f).font_family(ctx.family).text_color(ctx.heading)
            .leading(ctx.line_height).text_align(TextAlign::Center)
            .text_selectable(ctx.props.selectable);
        if (!ctx.props.selectable) m.disable_cursor(Cursor::IBeam);
        box.child(std::move(m));
    }
    if (ctx.props.copy_button) {
        Element copy = copy_button(ctx, "$$\n" + b.text + "\n$$",
                                   ctx.block_state("copied_math", b), "copy_math");
        box.child(std::move(copy));
    }
    if (ctx.props.parts.math_block) ctx.props.parts.math_block(box);
    return box;
}

} // namespace bamboo::markdown::ui
