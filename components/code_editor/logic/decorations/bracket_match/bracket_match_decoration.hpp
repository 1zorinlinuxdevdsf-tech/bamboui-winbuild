#pragma once

#include "../decoration.hpp"

#include <optional>
#include <utility>

namespace bamboo::code_editor::logic::decorations {

// Highlights the bracket matching the one at/near the caret (config pairs).
class BracketMatchDecoration final : public Decoration {
public:
    void on_buffer_changed(uint32_t dirty_start, uint32_t dirty_end) override;
    void prepare(uint32_t first_line, uint32_t last_line,
                 const DecorationContext& ctx) override;
    void decorate_line(uint32_t line, LineDecor& out,
                       const DecorationContext& ctx) override;

private:
    std::optional<std::pair<uint32_t, uint32_t>> match_;
    uint32_t caret_seen_ = UINT32_MAX;
    bool dirty_ = true;
};

} // namespace bamboo::code_editor::logic::decorations
