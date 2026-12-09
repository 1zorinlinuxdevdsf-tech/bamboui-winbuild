#include "fold_decoration.hpp"

namespace bamboo::code_editor::logic::decorations {

void FoldDecoration::on_buffer_changed(uint32_t, uint32_t) { dirty_ = true; }

void FoldDecoration::prepare(uint32_t first_line, uint32_t last_line,
                             const DecorationContext& ctx) {
    if (!dirty_ && !fold_starts_.empty()) return;
    dirty_ = false;
    fold_starts_.clear();
    if (first_line >= last_line) return;
    EditorBuffer& buffer = const_cast<EditorBuffer&>(ctx.buffer);
    const uint32_t start = buffer.line_start(first_line);
    const uint32_t end = buffer.line_end(last_line - 1);
    for (const auto& range : ctx.syntax.folds_in(start, end)) {
        const uint32_t begin = buffer.line_of_offset(range.first);
        const uint32_t finish = buffer.line_of_offset(range.second);
        if (finish > begin) fold_starts_.insert(begin);
    }
}

void FoldDecoration::decorate_line(uint32_t line, LineDecor& out,
                                   const DecorationContext& ctx) {
    (void)ctx;
    if (fold_starts_.count(line) != 0) out.gutter_suffix = " \xE2\x80\xBA";
}

} // namespace bamboo::code_editor::logic::decorations
