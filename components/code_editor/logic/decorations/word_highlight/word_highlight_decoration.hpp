#pragma once

#include "../decoration.hpp"

#include <vector>

namespace bamboo::code_editor::logic::decorations {

// Highlights every occurrence of the word under the caret in the window.
class WordHighlightDecoration final : public Decoration {
public:
    void on_buffer_changed(uint32_t dirty_start, uint32_t dirty_end) override;
    void prepare(uint32_t first_line, uint32_t last_line,
                 const DecorationContext& ctx) override;
    void decorate_line(uint32_t line, LineDecor& out,
                       const DecorationContext& ctx) override;

private:
    std::vector<std::pair<uint32_t, uint32_t>> hits_;
    std::string word_;
    uint32_t win_first_ = UINT32_MAX;
    uint32_t win_last_ = 0;
    bool dirty_ = true;
};

} // namespace bamboo::code_editor::logic::decorations
