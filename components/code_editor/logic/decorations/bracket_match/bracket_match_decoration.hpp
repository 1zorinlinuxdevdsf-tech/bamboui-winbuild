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
