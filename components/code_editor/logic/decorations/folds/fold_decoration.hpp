#pragma once

#include "../decoration.hpp"

#include <unordered_set>

namespace bamboo::code_editor::logic::decorations {

// folds.scm @fold ranges: marks foldable lines in the gutter with a chevron.
class FoldDecoration final : public Decoration {
public:
    void on_buffer_changed(uint32_t dirty_start, uint32_t dirty_end) override;
    void prepare(uint32_t first_line, uint32_t last_line,
                 const DecorationContext& ctx) override;
    void decorate_line(uint32_t line, LineDecor& out,
                       const DecorationContext& ctx) override;

private:
    std::unordered_set<uint32_t> fold_starts_;
    bool dirty_ = true;
};

} // namespace bamboo::code_editor::logic::decorations
