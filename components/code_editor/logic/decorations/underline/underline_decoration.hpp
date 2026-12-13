#pragma once

#include "../decoration.hpp"

#include <vector>

namespace bamboo::code_editor::logic::decorations {

// Host-supplied underlines (diagnostics, search hits). The decoration keeps a
// reference to the editor state's vector, so replacing its contents (the
// public set_editor_underlines API) is reflected on the next build without
// recreating the decoration stack.
class UnderlineDecoration final : public Decoration {
public:
    explicit UnderlineDecoration(const std::vector<EditorUnderline>* spans)
        : spans_(spans) {}

    void decorate_line(uint32_t line, LineDecor& out,
                       const DecorationContext& ctx) override;

private:
    const std::vector<EditorUnderline>* spans_ = nullptr;
};

} // namespace bamboo::code_editor::logic::decorations
