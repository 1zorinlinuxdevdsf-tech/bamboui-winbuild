#pragma once

#include <cstdint>
#include <string_view>
#include <vector>

namespace bamboo::code_editor::logic {

// Byte offset of every line start. Rebuilt wholesale from the materialized
// text when the buffer revision changes: one scan, no per-line bookkeeping
// to keep in sync with the piece table.
class LineIndex {
public:
    void rebuild(std::string_view text);

    [[nodiscard]] uint32_t line_count() const { return uint32_t(starts_.size()); }
    [[nodiscard]] uint32_t line_start(uint32_t line) const;
    // Exclusive end of the line content (before its newline, if any). The
    // caller passes the text size for the last line via `text_size` overloads
    // in EditorBuffer; here `line_end_of` needs the total, see EditorBuffer.
    [[nodiscard]] uint32_t line_end(uint32_t line, uint32_t text_size) const;
    [[nodiscard]] uint32_t line_of_offset(uint32_t offset) const;
    [[nodiscard]] uint32_t column_of_offset(uint32_t offset) const;
    [[nodiscard]] uint32_t offset_of(uint32_t line, uint32_t column, uint32_t text_size) const;

private:
    std::vector<uint32_t> starts_{0};
};

} // namespace bamboo::code_editor::logic
