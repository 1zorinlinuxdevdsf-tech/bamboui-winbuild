// Copyright 2026 BamboUI Contributors
//
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
//
//     http://www.apache.org/licenses/LICENSE-2.0
//
// Unless required by applicable law or agreed to in writing, software
// distributed under the License is distributed on an "AS IS" BASIS,
// WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
// See the License for the specific language governing permissions and
// limitations under the License.
//
// SPDX-License-Identifier: Apache-2.0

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
