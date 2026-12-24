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

#include "../decoration.hpp"

namespace bamboo::code_editor::logic::decorations {

// Spaces and tabs as markers. The mode comes from the paint context, which the
// viewport resolves from CodeEditorProps::whitespace plus the per-editor
// set_editor_whitespace() override. Emits nothing when the mode is None, when
// the line is outside the selection (Selection mode) or when the line has no
// whitespace, so the cost is one scan of the visible window.
class WhitespaceDecoration final : public Decoration {
public:
    void decorate_line(uint32_t line, LineDecor& out,
                       const DecorationContext& ctx) override;
};

} // namespace bamboo::code_editor::logic::decorations
