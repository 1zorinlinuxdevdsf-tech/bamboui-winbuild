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
