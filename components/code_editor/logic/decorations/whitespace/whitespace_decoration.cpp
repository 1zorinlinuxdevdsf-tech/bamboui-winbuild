#include "whitespace_decoration.hpp"

#include <algorithm>

namespace bamboo::code_editor::logic::decorations {

void WhitespaceDecoration::decorate_line(uint32_t line, LineDecor& out,
                                         const DecorationContext& ctx) {
    if (ctx.whitespace == WhitespaceMode::None || !ctx.measure) return;
    // The buffer's line accessors are the editor's mutable fast path (the
    // indent guide does the same const_cast); reading them does not mutate.
    EditorBuffer& buffer = const_cast<EditorBuffer&>(ctx.buffer);
    const uint32_t line_start = buffer.line_start(line);
    const uint32_t line_end = buffer.line_end(line);
    if (line_end <= line_start) return;

    uint32_t from = line_start;
    uint32_t to = line_end;
    if (ctx.whitespace == WhitespaceMode::Selection) {
        if (!ctx.selection.has_range()) return;
        const uint32_t sel_start = ctx.selection.start();
        const uint32_t sel_end = ctx.selection.end();
        if (sel_end <= line_start || sel_start >= line_end) return;
        from = std::max(from, sel_start);
        to = std::min(to, sel_end);
    }

    const std::string text = buffer.line_text(line);
    if (text.empty()) return;
    const float space_w = ctx.measure(" ");
    if (space_w <= 0.0f) return;
    // Theme token, not a hardcoded gray: the same muted foreground the editor
    // already uses, softened so markers never compete with the code.
    const Color color = with_alpha(ctx.theme.fg_muted, 0.62f);
    const float tab_w = std::max(space_w, ctx.measure("\t"));

    for (uint32_t offset = from; offset < to;) {
        const uint32_t local = offset - line_start;
        if (local >= text.size()) break;
        const char c = text[local];
        if (c != ' ' && c != '\t') {
            ++offset; // continuation bytes never match ' ' or '\t'
            continue;
        }
        const float x = ctx.measure(std::string_view(text).substr(0, local));
        LineDecor::Marker marker;
        marker.x = x;
        marker.w = c == '\t' ? tab_w : space_w;
        marker.color = color;
        marker.tab = c == '\t';
        out.markers.push_back(marker);
        ++offset;
    }
}

} // namespace bamboo::code_editor::logic::decorations
