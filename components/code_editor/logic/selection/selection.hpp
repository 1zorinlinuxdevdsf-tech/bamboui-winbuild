#pragma once

#include <cstdint>

namespace bamboo::code_editor::logic {

// The editor's own selection model (single cursor in v1, shaped so extra
// cursors can join later without breaking callers): byte offsets into the
// buffer, anchor fixed while the focus (caret) moves.
struct Selection {
    uint32_t anchor = 0;
    uint32_t focus = 0;

    [[nodiscard]] uint32_t start() const { return anchor < focus ? anchor : focus; }
    [[nodiscard]] uint32_t end() const { return anchor < focus ? focus : anchor; }
    [[nodiscard]] bool has_range() const { return anchor != focus; }
    [[nodiscard]] uint32_t caret() const { return focus; }

    void collapse(uint32_t pos) {
        anchor = pos;
        focus = pos;
    }
    void set_range(uint32_t range_anchor, uint32_t range_focus) {
        anchor = range_anchor;
        focus = range_focus;
    }
};

} // namespace bamboo::code_editor::logic
