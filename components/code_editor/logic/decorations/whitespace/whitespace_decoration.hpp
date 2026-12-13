#pragma once

#include "../decoration.hpp"

namespace bamboo::code_editor::logic::decorations {

// Spaces and tabs as markers. The mode comes from the paint context, which the
// viewport resolves from CodeEditorProps::whitespace plus the per-editor
// set_editor_whitespace() override. Emits nothing when the mode is None, when
// the line is outside the selection (Selection mode) or when the line has no
// whitespace, so the cost is one scan of the visible window.
class WhitespaceDecoration final : public Decoration {
public:
    void decorate_line(uint32_t line, LineDecor& out,
                       const DecorationContext& ctx) override;
};

} // namespace bamboo::code_editor::logic::decorations
