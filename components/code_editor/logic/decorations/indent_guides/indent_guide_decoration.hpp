#pragma once

#include "../decoration.hpp"

namespace bamboo::code_editor::logic::decorations {

// Indent guides: one vertical line per indent unit on each line, placed
// on the line's own rendered leading whitespace (the Innerta model):
// visual column from the actual prefix measured in the editor font,
// blank lines inherit the minimum neighbour column, count is
// ceil(column / unit). Window- and query-independent by construction.
class IndentGuideDecoration final : public Decoration {
public:
    void on_buffer_changed(uint32_t dirty_start, uint32_t dirty_end) override;
    void prepare(uint32_t first_line, uint32_t last_line,
                 const DecorationContext& ctx) override;
    void decorate_line(uint32_t line, LineDecor& out,
                       const DecorationContext& ctx) override;

private:
    std::vector<float> cols_; // measured indent width per window line
    float unit_width_ = 0.0f; // one indent unit in editor-font pixels
    uint32_t unit_revision_ = UINT32_MAX;
    float unit_font_size_ = -1.0f;
    std::string unit_family_;
    uint32_t cached_revision_ = UINT32_MAX;
    float cached_font_size_ = -1.0f;
    std::string cached_family_;
    uint32_t window_first_ = 0;
    bool dirty_ = true;
};

} // namespace bamboo::code_editor::logic::decorations
