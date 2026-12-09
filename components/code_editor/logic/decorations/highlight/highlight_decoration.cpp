#include "highlight_decoration.hpp"

#include <algorithm>
#include <string_view>

namespace bamboo::code_editor::logic::decorations {

namespace {

bool starts_with(std::string_view value, std::string_view prefix) {
    return value.size() >= prefix.size() && value.substr(0, prefix.size()) == prefix;
}

struct CaptureStyle {
    Color color = colors::transparent;
    FontWeight weight = FontWeight::Regular;
    bool italic = false;
};

// Capture name -> theme token. The mapping lives here (not in the editor
// core) so themes recolor highlighting without touching the syntax engine.
CaptureStyle style_for(std::string_view name, const Theme& theme) {
    CaptureStyle style;
    style.color = theme.fg;
    if (starts_with(name, "comment")) {
        style.color = theme.fg_muted;
        style.italic = true;
    } else if (starts_with(name, "string") || starts_with(name, "character")) {
        style.color = theme.success;
    } else if (starts_with(name, "keyword") || starts_with(name, "operator")) {
        style.color = starts_with(name, "operator") ? theme.fg : theme.primary;
    } else if (starts_with(name, "type") || starts_with(name, "function") ||
               starts_with(name, "tag")) {
        style.color = theme.primary;
    } else if (starts_with(name, "constant") || starts_with(name, "number") ||
               starts_with(name, "boolean")) {
        style.color = theme.danger;
    } else if (starts_with(name, "error")) {
        style.color = theme.danger;
    } else if (starts_with(name, "punctuation")) {
        style.color = theme.fg_muted;
    } else if (starts_with(name, "markup.heading")) {
        style.color = theme.primary;
        style.weight = FontWeight::SemiBold;
    } else if (starts_with(name, "markup")) {
        style.color = theme.primary;
    }
    return style;
}

} // namespace

void HighlightDecoration::on_buffer_changed(uint32_t, uint32_t) { dirty_ = true; }

void HighlightDecoration::prepare(uint32_t first_line, uint32_t last_line,
                                  const DecorationContext& ctx) {
    if (!dirty_ && first_line == window_first_ && last_line == window_last_) return;
    window_first_ = first_line;
    window_last_ = last_line;
    dirty_ = false;
    spans_.clear();
    by_line_.clear();
    wide_.clear();
    if (first_line >= last_line) return;
    // Buffer is logically const here; line offsets go through the context's
    // mutable buffer reference via the syntax engine's range inputs only.
    EditorBuffer& buffer = const_cast<EditorBuffer&>(ctx.buffer);
    const uint32_t start = buffer.line_start(first_line);
    const uint32_t end = buffer.line_end(last_line - 1);
    spans_ = ctx.syntax.highlights_in(start, end);
    for (const auto& span : spans_) {
        if (span.end <= span.start) continue;
        const uint32_t l0 = buffer.line_of_offset(span.start);
        const uint32_t l1 = buffer.line_of_offset(span.end - 1);
        if (l1 < first_line || l0 >= last_line) continue;
        const uint32_t a = std::max(l0, first_line);
        const uint32_t b = std::min(l1, last_line - 1);
        if (b - a > 64) {
            wide_.push_back(&span);
            continue;
        }
        for (uint32_t line = a; line <= b; ++line) by_line_[line].push_back(&span);
    }
}

void HighlightDecoration::decorate_line(uint32_t line, LineDecor& out,
                                        const DecorationContext& ctx) {
    // EditorBuffer line queries are non-const (lazy index); the context
    // already hands us the live buffer, so this cast is just const plumbing.
    EditorBuffer& buffer = const_cast<EditorBuffer&>(ctx.buffer);
    const std::string text = buffer.line_text(line);
    if (text.empty() || spans_.empty()) return;
    const uint32_t line_start = buffer.line_start(line);

    const auto bucket = by_line_.find(line);
    const std::vector<const SyntaxEngine::CaptureSpan*>& mine =
        bucket != by_line_.end() ? bucket->second : wide_;
    // Segment boundaries: line edges plus every span edge inside the line.
    // (mine holds this line's bucket; wide spans are appended per run below.)
    std::vector<uint32_t> cuts{0, uint32_t(text.size())};
    for (const SyntaxEngine::CaptureSpan* span : mine) {
        if (span->end <= line_start || span->start >= line_start + text.size()) continue;
        cuts.push_back(std::max(span->start, line_start) - line_start);
        cuts.push_back(std::min(span->end, line_start + uint32_t(text.size())) - line_start);
    }
    for (const SyntaxEngine::CaptureSpan* span : wide_) {
        if (span->end <= line_start || span->start >= line_start + text.size()) continue;
        cuts.push_back(std::max(span->start, line_start) - line_start);
        cuts.push_back(std::min(span->end, line_start + uint32_t(text.size())) - line_start);
    }
    std::sort(cuts.begin(), cuts.end());
    cuts.erase(std::unique(cuts.begin(), cuts.end()), cuts.end());

    for (size_t i = 0; i + 1 < cuts.size(); ++i) {
        const uint32_t a = line_start + cuts[i];
        const uint32_t b = line_start + cuts[i + 1];
        // Winning capture: the most specific (shortest) covering span.
        const SyntaxEngine::CaptureSpan* best = nullptr;
        auto consider = [&](const SyntaxEngine::CaptureSpan* span) {
            if (span->start <= a && b <= span->end &&
                (!best || (span->end - span->start) <= (best->end - best->start))) {
                best = span;
            }
        };
        for (const SyntaxEngine::CaptureSpan* span : mine) consider(span);
        for (const SyntaxEngine::CaptureSpan* span : wide_) consider(span);
        TextRun run;
        run.text = text.substr(cuts[i], cuts[i + 1] - cuts[i]);
        if (best) {
            const CaptureStyle style = style_for(best->name, ctx.theme);
            run.color = style.color;
            run.weight = style.weight;
            run.italic = style.italic;
        } else {
            run.color = ctx.theme.fg;
        }
        if (!out.runs.empty() && out.runs.back().color.r == run.color.r &&
            out.runs.back().color.g == run.color.g &&
            out.runs.back().color.b == run.color.b &&
            out.runs.back().weight == run.weight && out.runs.back().italic == run.italic) {
            out.runs.back().text += run.text;
        } else {
            out.runs.push_back(std::move(run));
        }
    }
}

} // namespace bamboo::code_editor::logic::decorations
