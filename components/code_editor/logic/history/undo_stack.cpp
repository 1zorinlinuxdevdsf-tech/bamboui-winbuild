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

#include "undo_stack.hpp"

#include <algorithm>

namespace bamboo::code_editor::logic {

namespace {

bool is_pure_insert(const EditRecord& e) { return e.removed.empty() && !e.inserted.empty(); }
bool is_pure_erase(const EditRecord& e) { return e.inserted.empty() && !e.removed.empty(); }

} // namespace

void UndoStack::push(const EditRecord& record) {
    redo_.clear();
    if (!undo_.empty()) {
        Unit& last = undo_.back();
        if (last.edits.size() == 1) {
            EditRecord& prev = last.edits.front();
            const bool typing_run = is_pure_insert(prev) && is_pure_insert(record) &&
                                    record.pos == prev.pos + uint32_t(prev.inserted.size());
            const bool delete_run = is_pure_erase(prev) && is_pure_erase(record) &&
                                    (record.pos + uint32_t(record.removed.size()) == prev.pos ||
                                     record.pos == prev.pos);
            if (typing_run || delete_run) {
                last.edits.push_back(record);
                return;
            }
        }
    }
    undo_.push_back(Unit{{record}});
}

bool UndoStack::undo(EditorBuffer& buffer) {
    if (undo_.empty()) return false;
    Unit unit = std::move(undo_.back());
    undo_.pop_back();
    for (auto it = unit.edits.rbegin(); it != unit.edits.rend(); ++it) {
        buffer.apply(*it, true);
    }
    redo_.push_back(std::move(unit));
    return true;
}

bool UndoStack::redo(EditorBuffer& buffer) {
    if (redo_.empty()) return false;
    Unit unit = std::move(redo_.back());
    redo_.pop_back();
    for (const EditRecord& edit : unit.edits) {
        buffer.apply(edit, false);
    }
    undo_.push_back(std::move(unit));
    return true;
}

} // namespace bamboo::code_editor::logic
