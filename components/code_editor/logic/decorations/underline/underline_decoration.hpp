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

#include <vector>

namespace bamboo::code_editor::logic::decorations {

// Host-supplied underlines (diagnostics, search hits). The decoration keeps a
// reference to the editor state's vector, so replacing its contents (the
// public set_editor_underlines API) is reflected on the next build without
// recreating the decoration stack.
class UnderlineDecoration final : public Decoration {
public:
    explicit UnderlineDecoration(const std::vector<EditorUnderline>* spans)
        : spans_(spans) {}

    void decorate_line(uint32_t line, LineDecor& out,
                       const DecorationContext& ctx) override;

private:
    const std::vector<EditorUnderline>* spans_ = nullptr;
};

} // namespace bamboo::code_editor::logic::decorations
