#pragma once

#include "../buffer/buffer.hpp"

#include <cstdint>
#include <vector>

namespace bamboo::code_editor::logic {

// Undo/redo over EditRecords (never text snapshots). Consecutive typing and
// consecutive backspaces coalesce into one undo unit, like every editor.
class UndoStack {
public:
    // Records an edit that was already applied to `buffer`.
    void push(const EditRecord& record);
    bool undo(EditorBuffer& buffer);
    bool redo(EditorBuffer& buffer);
    void clear() {
        undo_.clear();
        redo_.clear();
    }
    [[nodiscard]] bool can_undo() const { return !undo_.empty(); }
    [[nodiscard]] bool can_redo() const { return !redo_.empty(); }

private:
    struct Unit {
        std::vector<EditRecord> edits;
    };
    std::vector<Unit> undo_;
    std::vector<Unit> redo_;
};

} // namespace bamboo::code_editor::logic
